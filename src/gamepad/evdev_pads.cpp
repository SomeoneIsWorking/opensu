#include "evdev_pads.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <format>
#include <ranges>
#include <system_error>
#include <utility>

#include <fcntl.h>
#include <poll.h>
#include <sys/eventfd.h>
#include <sys/inotify.h>
#include <unistd.h>

#include <linux/input-event-codes.h>

#include "device/handheld.hpp"
#include "lucent/log.h"
#include "pad_listing.hpp"
#include "pad_service_lock.hpp"
#include "rumble_gain.hpp"

namespace opensu::gamepad {
namespace {

/// Owners of a kept pad nobody sits at: `kept_` and `seats_`.
constexpr long unseated = 2;
/// How often the bars' slots are asked whether a remote is there.
constexpr std::chrono::seconds askEvery{1};
/// How often the service tries again for a pad another reader holds.
constexpr std::chrono::seconds regrabEvery{1};
/// How often the shell asks opensu-pads again for a session while its lock is held.
constexpr std::chrono::seconds borrowEvery{1};

std::system_error lastError(const char* what) {
    return std::system_error{errno, std::generic_category(), what};
}

} // namespace

EvdevPads::Pad::Pad(EvdevDevice opened, Forwarding forwarding)
    : device{std::move(opened)}, layout{layoutNow()}, translator{capabilities(), forwarding},
      forwarding{forwarding} {
    if (const std::optional<JoyConSide> side = device ? device->joyConSide() : std::nullopt) {
        joycon = JoyCon{.side = *side, .layout = JoyConLayout::sideways(*side)};
    }
    // The translator starts from the pad's present state, so the first resume is right.
    restart({}, {}, {});
}

EvdevPads::Pad::Pad(WiiSlot& remote)
    : slot{&remote}, layout{layoutNow()}, translator{capabilities()} {
    restart({}, {}, {});
}

std::string EvdevPads::Pad::id() const {
    return (device ? device->node() : slot->node()).string();
}

const std::string& EvdevPads::Pad::name() const {
    return device ? device->shownName() : slot->name();
}

std::optional<WiiRemoteLayout> EvdevPads::Pad::layoutNow() const {
    if (!device) {
        const std::optional<WiiRemotePart> plugged = slot->extension();
        return plugged ? WiiRemoteLayout{*plugged, WiiSlot::capabilitiesOf(*plugged)}
                       : WiiRemoteLayout{};
    }
    if (!device->wiiRemotePart()) {
        return std::nullopt;
    }
    const std::optional<WiiRemotePart> plugged =
        extension ? extension->wiiRemotePart() : std::nullopt;
    return plugged ? WiiRemoteLayout{*plugged, extension->capabilities()} : WiiRemoteLayout{};
}

PadCapabilities EvdevPads::Pad::capabilities() const {
    if (joycon && device) {
        PadCapabilities pad = joycon->layout.capabilities(joycon->side, device->capabilities());
        if (partner) {
            const PadCapabilities other =
                joycon->layout.capabilities(otherHalf(joycon->side), partner->capabilities());
            pad.keys.insert(other.keys.begin(), other.keys.end());
            pad.axes.insert(other.axes.begin(), other.axes.end());
        }
        return pad;
    }
    if (layout) {
        return layout->capabilities();
    }
    return device ? device->capabilities() : PadCapabilities{};
}

std::vector<PadEvent> EvdevPads::Pad::translatable(const std::vector<PadEvent>& read,
                                                   WiiRemotePart part) const {
    if (!layout) {
        return read;
    }
    std::vector<PadEvent> mapped;
    for (const PadEvent& event : read) {
        if (const std::optional<PadEvent> to = layout->map(part, event)) {
            mapped.push_back(*to);
        }
    }
    return mapped;
}

std::vector<PadEvent> EvdevPads::Pad::fromJoyCon(const std::vector<PadEvent>& read,
                                                 JoyConSide half) const {
    std::vector<PadEvent> mapped;
    if (!joycon) {
        return mapped;
    }
    for (const PadEvent& event : read) {
        if (const std::optional<PadEvent> to = joycon->layout.map(half, event)) {
            mapped.push_back(*to);
        }
    }
    return mapped;
}

std::vector<PadEvent> EvdevPads::Pad::translatable(const std::vector<WiiPartEvent>& read) const {
    std::vector<PadEvent> mapped;
    if (!layout) {
        return mapped;
    }
    for (const WiiPartEvent& event : read) {
        if (const std::optional<PadEvent> to = layout->map(event.part, event.event)) {
            mapped.push_back(*to);
        }
    }
    return mapped;
}

PadCalibration EvdevPads::Pad::calibrationIn(const PadCalibrations& calibrations) const {
    if (!device) {
        return {};
    }
    const auto found = calibrations.find(calibrationKey(device->name(), device->uniq()));
    return found != calibrations.end() ? found->second : PadCalibration{};
}

void EvdevPads::Pad::calibrate(const PadCalibrations& calibrations) {
    PadCalibration calibration = calibrationIn(calibrations);
    gyroRest = calibration.gyroRest.value_or(GyroRest{});
    translator.setCalibration(std::move(calibration));
}

void EvdevPads::Pad::restart(const ChordTriggers& chords, const ForwardMap& map,
                             const PadCalibrations& calibrations) {
    translator = PadTranslator{capabilities(), forwarding};
    calibrate(calibrations);
    translator.setChords(chords);
    translator.setForwardMap(map);
    std::vector<PadEvent> ignored;
    std::vector<Event> controls;
    const auto feed = [&](const std::vector<PadEvent>& events) {
        for (const PadEvent& event : events) {
            translator.translate(event, ignored, controls, ChordGate::Clock::now());
        }
    };
    if (!device) {
        feed(translatable(slot->state()));
        return;
    }
    if (joycon) {
        feed(fromJoyCon(device->state(), joycon->side));
        if (partner) {
            feed(fromJoyCon(partner->state(), otherHalf(joycon->side)));
        }
        return;
    }
    feed(translatable(device->state(), WiiRemotePart::Remote));
    const std::optional<WiiRemotePart> plugged =
        extension ? extension->wiiRemotePart() : std::nullopt;
    if (plugged) {
        feed(translatable(extension->state(), *plugged));
    }
}

EvdevPads::EvdevPads(std::filesystem::path inputDir, std::optional<device::HidPlaces> barSlots,
                     OwnVirtualPads own, PadReader reader, std::filesystem::path serviceDir,
                     std::optional<std::vector<VirtualPad::UsbId>> foreign)
    : inputDir_{std::move(inputDir)}, barSlots_{std::move(barSlots)}, own_{own}, reader_{reader},
      serviceDir_{std::move(serviceDir)}, foreign_{std::move(foreign)} {
    wake_ = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    if (wake_ < 0) {
        throw lastError("eventfd");
    }
    watch_ = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
    if (watch_ < 0) {
        ::close(wake_);
        throw lastError("inotify_init1");
    }
    // udev creates a node, then grants access to it: a pad becomes readable on the attribute
    // change, not the creation.
    inputWatch_ = inotify_add_watch(watch_, inputDir_.c_str(), IN_CREATE | IN_ATTRIB);
    if (inputWatch_ < 0) {
        const std::system_error failure = lastError("inotify_add_watch");
        ::close(watch_);
        ::close(wake_);
        throw failure;
    }
    if (barSlots_) {
        hidWatch_ = inotify_add_watch(watch_, barSlots_->dev.c_str(), IN_CREATE | IN_ATTRIB);
        if (hidWatch_ < 0) {
            lucent::info("gamepad", "DolphinBars plugged in later are not seen: {} is not watched",
                         barSlots_->dev.string());
        }
    }
    if (reader_ == PadReader::Service && !serviceDir_.empty()) {
        lender_ = std::make_unique<PadLender>(serviceDir_);
    }
    scan();
    openSlots();
    thread_ = std::jthread{[this](const std::stop_token& stop) {
        run(stop);
    }};
}

EvdevPads::~EvdevPads() {
    thread_.request_stop();
    wake();
    thread_.join();
    ::close(watch_);
    ::close(wake_);
}

std::vector<Event> EvdevPads::takeEvents() {
    const std::lock_guard lock{mutex_};
    return std::exchange(events_, {});
}

std::map<std::string, PadAxes> EvdevPads::axes() const {
    const std::lock_guard lock{mutex_};
    return axes_;
}

std::map<std::string, Motion> EvdevPads::motions() const {
    const std::lock_guard lock{mutex_};
    return motions_;
}

std::map<std::string, Turn> EvdevPads::takeTurns() {
    const std::lock_guard lock{mutex_};
    std::map<std::string, Turn> turns;
    for (auto& [id, tally] : turns_) {
        turns.emplace(id, tally.take());
    }
    return turns;
}

std::map<std::string, TriggerPulls> EvdevPads::takePulls() {
    const std::lock_guard lock{mutex_};
    std::map<std::string, TriggerPulls> pulls;
    for (auto& [id, tally] : pulls_) {
        pulls.emplace(id, tally.take());
    }
    return pulls;
}

std::vector<PadInfo> EvdevPads::connected() const {
    const std::lock_guard lock{mutex_};
    return connected_;
}

std::optional<device::BatteryStatus> EvdevPads::battery(const PadInfo& pad) const {
    return batteries_.read(pad.uniq);
}

HeldPads EvdevPads::hold(ForwardMap map, WiiRemoteHold remotes, KeptPads kept, PadShown shown) {
    std::unique_lock lock{mutex_};
    wanted_.map = std::move(map);
    wanted_.remotes = remotes;
    wanted_.blocked = false;
    const bool readsKept = kept == KeptPads::Read && keptKind_.has_value();
    wanted_.kept = readsKept ? KeptPads::Read : KeptPads::Unseen;
    // The kept pads take an id of their own, so a game that does not read them never sees one.
    const VirtualPad::Kind xbox = readsKept ? *keptKind_ : xboxKind(lock);
    wanted_.xbox = xboxKind(lock);
    wanted_.shown = shown;
    request(lock, Claim::Game);
    if (keptFolder_) {
        // Those who played the last game may have left.
        keptFolder_->showOnly(playedKept());
    }
    if (appliedMissed_ && !foreign_) {
        return {};
    }
    return {.environment = environmentWith(xbox, shown, lock),
            .padGuid = VirtualPad::sdlGuid(xbox),
            .motion = appliedMotion_};
}

std::vector<std::string> EvdevPads::gameEnvironment() const {
    const std::unique_lock lock{mutex_};
    return environmentWith(xboxKind(lock), PadShown::Xbox, lock);
}

std::vector<std::string>
EvdevPads::environmentWith(VirtualPad::Kind xbox, PadShown shown,
                           const std::unique_lock<std::mutex>& held) const {
    // Only the virtual pads: a uinput Xbox one, and the kind made through uhid.
    const VirtualPad::UsbId xboxId = VirtualPad::idOf(xbox);
    std::string allowed = std::format("0x{:04x}/0x{:04x}", xboxId.vendor, xboxId.product);
    for (const VirtualPad::Kind lent : lentKinds_) {
        // The service pads the borrowed controllers drive.
        if (!suits(lent, shown)) {
            continue;
        }
        const VirtualPad::UsbId id = VirtualPad::idOf(lent);
        allowed += std::format(",0x{:04x}/0x{:04x}", id.vendor, id.product);
    }
    std::vector<std::string> environment;
    std::optional<VirtualPad::Kind> uhid;
    if (shown == PadShown::PlayStation) {
        uhid = dualShock4Kind(held);
    } else if (shown == PadShown::Xbox) {
        uhid = VirtualPad::wirelessXboxBeside(connectedUsbIds(held));
    }
    if (uhid) {
        const VirtualPad::UsbId id = VirtualPad::idOf(*uhid);
        const std::string usb = std::format("0x{:04x}/0x{:04x}", id.vendor, id.product);
        allowed += "," + usb;
        if (shown == PadShown::Xbox) {
            // Proton then reads it through SDL as an XInput pad, never as its raw HID device. A
            // DualShock 4 is shown to a game that reads the raw one itself.
            environment.push_back("PROTON_DISABLE_HIDRAW=" + usb);
        }
    }
    if (foreign_ && std::ranges::find(*foreign_, xboxId) != foreign_->end()) {
        // A real pad has every id a virtual one could take: the game gets none.
        allowed = "0x0000/0x0000";
    }
    environment.push_back("SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT=" + allowed);
    return environment;
}

void EvdevPads::release(Claim after) {
    std::unique_lock lock{mutex_};
    wanted_.map = {};
    wanted_.remotes = WiiRemoteHold::AsPads;
    wanted_.kept = KeptPads::Unseen;
    wanted_.shown = PadShown::Xbox;
    wanted_.blocked = false;
    wanted_.seat.reset();
    wanted_.lead.reset();
    request(lock, after);
}

void EvdevPads::claim(Claim claim) {
    std::unique_lock lock{mutex_};
    request(lock, claim);
}

void EvdevPads::request(std::unique_lock<std::mutex>& lock, Claim claim) {
    wanted_.claim = claim;
    awaitApplied(lock, ++wanted_.serial);
}

void EvdevPads::awaitApplied(std::unique_lock<std::mutex>& lock, std::uint64_t serial) {
    wake();
    appliedChanged_.wait(lock, [this, serial] {
        return appliedSerial_ >= serial;
    });
}

void EvdevPads::setBlocked(bool blocked) {
    const std::lock_guard lock{mutex_};
    wanted_.blocked = blocked;
    ++wanted_.serial;
    wake();
}

void EvdevPads::setForwardMap(ForwardMap map) {
    std::unique_lock lock{mutex_};
    wanted_.map = std::move(map);
    awaitApplied(lock, ++wanted_.serial);
}

void EvdevPads::setChords(ChordTriggers chords) {
    std::unique_lock lock{mutex_};
    wanted_.chords = std::move(chords);
    awaitApplied(lock, ++wanted_.serial);
}

void EvdevPads::tapGuide(const std::string& source) {
    {
        const std::lock_guard lock{mutex_};
        guideTaps_.push_back(source);
    }
    wake();
}

void EvdevPads::setCalibrations(PadCalibrations calibrations) {
    std::unique_lock lock{mutex_};
    wanted_.calibrations = std::move(calibrations);
    awaitApplied(lock, ++wanted_.serial);
}

void EvdevPads::setLead(const std::string& id) {
    std::unique_lock lock{mutex_};
    const auto pad = std::ranges::find(connected_, id, &PadInfo::id);
    wanted_.lead = pad == connected_.end()
                       ? std::nullopt
                       : std::optional{PadPlace{.key = pad->calibration, .id = pad->id}};
    awaitApplied(lock, ++wanted_.serial);
}

void EvdevPads::setOrder(const PadOrder& order) {
    std::unique_lock lock{mutex_};
    wanted_.order = order;
    wanted_.lead.reset();
    awaitApplied(lock, ++wanted_.serial);
}

bool EvdevPads::arrange() {
    const std::lock_guard lock{mutex_};
    std::vector<PadInfo> ordered = inPlayerOrder(connected_, applied_.order, applied_.lead);
    if (std::ranges::equal(ordered, connected_, {}, &PadInfo::id, &PadInfo::id)) {
        return false;
    }
    connected_ = std::move(ordered);
    std::ranges::stable_sort(pads_, {}, [this](const auto& pad) {
        return std::ranges::find(connected_, pad->id(), &PadInfo::id) - connected_.begin();
    });
    reseat_ = true;
    return true;
}

void EvdevPads::applyAll(const Wanted& wanted) {
    missed_ = false;
    seatPlayers(wanted);
    for (const auto& pad : pads_) {
        if (!apply(*pad, wanted)) {
            missed_ = true;
        }
    }
}

void EvdevPads::seatPlayers(const Wanted& wanted) {
    if (reader_ == PadReader::Service) {
        return;
    }
    using Seat = std::shared_ptr<VirtualPad>;
    const bool game = wanted.claim == Claim::Game || wanted.claim == Claim::Away;
    std::vector<Pad*> borrowed;
    std::vector<Seat> borrowedSeats;
    std::vector<Pad*> own;
    std::vector<Seat> ownSeats;
    for (const auto& pad : pads_) {
        if (pad->lent) {
            borrowed.push_back(pad.get());
            borrowedSeats.push_back(standInFor(*pad, wanted, game));
        } else if (game && pad->made && pad->output == pad->made.get()) {
            own.push_back(pad.get());
            ownSeats.push_back(pad->made);
        }
    }
    const auto listed = [](const Seat& seat) {
        return listingOf(seat->node());
    };
    if (game) {
        std::ranges::stable_sort(borrowedSeats, {}, listed);
        std::ranges::stable_sort(ownSeats, {}, listed);
    }
    // Every seat that changes hands is rested before anyone takes it.
    for (std::size_t i = 0; i < borrowed.size(); ++i) {
        Pad& pad = *borrowed[i];
        if (pad.seat && pad.seat != borrowedSeats[i] && pad.output == pad.seat.get()) {
            unseat(pad);
        }
    }
    for (std::size_t i = 0; i < own.size(); ++i) {
        if (own[i]->made != ownSeats[i]) {
            unseat(*own[i]);
        }
    }
    for (std::size_t i = 0; i < borrowed.size(); ++i) {
        Pad& pad = *borrowed[i];
        pad.seat = std::move(borrowedSeats[i]);
        if (!game || suits(pad.made->kind(), wanted.shown)) {
            pad.own.reset();
        }
    }
    for (std::size_t i = 0; i < own.size(); ++i) {
        Pad& pad = *own[i];
        if (pad.output == nullptr) {
            pad.made = std::move(ownSeats[i]);
            pad.output = pad.made.get();
            const std::lock_guard lock{mutex_};
            drive(pad.output);
        }
    }
}

void EvdevPads::unseat(Pad& pad) {
    if (pad.live) {
        write(pad, pad.translator.rest());
        pad.output->still();
        pad.live = false;
    }
    undrive(pad.output);
    pad.motors.reset();
    pad.output = nullptr;
}

void EvdevPads::setRumbleStrength(int percent) {
    const std::lock_guard lock{mutex_};
    wanted_.rumble = percent;
    ++wanted_.serial;
    wake();
}

void EvdevPads::setPadStrengths(const PadStrengths& strengths) {
    const std::lock_guard lock{mutex_};
    wanted_.strengths = strengths;
    ++wanted_.serial;
    wake();
}

int EvdevPads::strengthOf(const Pad& pad, int percent, const PadStrengths& strengths) {
    if (!pad.device) {
        return percent;
    }
    const auto own = strengths.find(calibrationKey(pad.device->name(), pad.device->uniq()));
    return own == strengths.end() ? percent : percent * own->second / 100;
}

void EvdevPads::setRumble(const Pad& pad, int percent) const {
    if (!pad.device) {
        return;
    }
    if (reader_ == PadReader::Service) {
        // The service pad carries the strength, for every program that rumbles it.
        if (pad.output == nullptr || pad.output->node().empty()) {
            return;
        }
        const std::string refused = writeRumbleGain(pad.output->node(), percent);
        if (!refused.empty()) {
            lucent::warn("gamepad", "{}'s service pad keeps full strength: {}", pad.name(),
                         refused);
        }
        return;
    }
    if (pad.lent) {
        // Its gain stays full: a lent pad always drives its service pad, whose rumble is scaled.
        return;
    }
    const int gain = pad.output == nullptr ? percent : 100;
    const std::string refused = writeRumbleGain(pad.device->node(), gain);
    if (!refused.empty()) {
        lucent::info("gamepad", "{} keeps its own rumble strength: {}", pad.name(), refused);
    }
}

void EvdevPads::rumble(const std::string& source, const Rumble& rumble) {
    {
        const std::lock_guard lock{mutex_};
        askedRumble_.push_back({source, rumble});
    }
    wake();
}

void EvdevPads::playAsked(const AskedRumble& asked) {
    for (const auto& pad : pads_) {
        if (!pad->device || (!asked.source.empty() && pad->id() != asked.source)) {
            continue;
        }
        // A pad driving no virtual pad already has the player's strength as its gain (`setRumble`).
        const bool gained = pad->output == nullptr && !pad->lent;
        const int strength =
            gained ? 100 : strengthOf(*pad, applied_.rumble.value_or(100), applied_.strengths);
        const std::string refused = openMotors(*pad).play(atStrength(asked.rumble, strength));
        if (!refused.empty() && !pad->motorsRefused) {
            lucent::info("gamepad", "{} plays no game's rumble: {}", pad->name(), refused);
            pad->motorsRefused = true;
        }
    }
}

void EvdevPads::forwardRumble(VirtualPad& output) {
    const std::optional<Rumble> rumble = output.takeRumble();
    if (!rumble) {
        return;
    }
    const auto driver = std::ranges::find_if(pads_, [&output](const auto& pad) {
        return pad->output == &output && pad->device;
    });
    if (driver == pads_.end()) {
        return;
    }
    Pad& pad = **driver;
    // The service plays a program's rumble at the gain it set on the service pad.
    const int strength = reader_ == PadReader::Service
                             ? output.strength()
                             : strengthOf(pad, applied_.rumble.value_or(100), applied_.strengths);
    const std::string refused = openMotors(pad).play(atStrength(*rumble, strength));
    if (!refused.empty() && !pad.motorsRefused) {
        lucent::info("gamepad", "{} plays no game's rumble: {}", pad.name(), refused);
        pad.motorsRefused = true;
    }
}

PadMotors& EvdevPads::openMotors(Pad& pad) {
    if (pad.motors) {
        return *pad.motors;
    }
    if (pad.motorsFd) {
        return pad.motors.emplace(pad.motorsFd.get());
    }
    return pad.motors.emplace(pad.device.value().node());
}

void EvdevPads::setWiiPointerRange(const WiiPointerRange& range) {
    const std::lock_guard lock{mutex_};
    wanted_.pointer = range;
    ++wanted_.serial;
    wake();
}

std::shared_ptr<VirtualPad> EvdevPads::lendPad() {
    std::unique_lock lock{mutex_};
    wanted_.lent = true;
    awaitApplied(lock, ++wanted_.serial);
    return lentPad_;
}

void EvdevPads::returnPad() {
    std::unique_lock lock{mutex_};
    wanted_.lent = false;
    awaitApplied(lock, ++wanted_.serial);
    lentPad_.reset();
}

bool EvdevPads::takeSeat(std::shared_ptr<VirtualPad> seat) {
    std::unique_lock lock{mutex_};
    wanted_.seat = std::move(seat);
    awaitApplied(lock, ++wanted_.serial);
    return wanted_.seat && std::ranges::find(driven_, wanted_.seat.get()) != driven_.end();
}

std::vector<std::filesystem::path> EvdevPads::keepVirtualPads(std::size_t count,
                                                              const KeptPadPlaces& places) {
    std::unique_lock lock{mutex_};
    wanted_.keep = count;
    awaitApplied(lock, ++wanted_.serial);
    keptFolder_.reset();
    if (!keptNodes_.empty()) {
        keptFolder_.emplace(places);
        keptFolder_->showOnly(playedKept());
    }
    return keptNodes_;
}

std::shared_ptr<VirtualPad> EvdevPads::seatPad() {
    const std::lock_guard lock{mutex_};
    if (wanted_.kept != KeptPads::Read) {
        return nullptr;
    }
    // The first free one: a game with one player reads the first controller.
    for (const auto& seat : seats_) {
        if (seat.use_count() == unseated &&
            std::ranges::find(driven_, seat.get()) == driven_.end()) {
            if (keptFolder_) {
                keptFolder_->show(seat->node());
            }
            return seat;
        }
    }
    return nullptr;
}

std::shared_ptr<VirtualPad> EvdevPads::motionPad(PadShown shown) {
    VirtualPad::Kind xbox{};
    {
        const std::unique_lock lock{mutex_};
        xbox = xboxKind(lock);
    }
    return makeMotionPad(xbox, shown, {});
}

void EvdevPads::keep(std::size_t count) {
    while (kept_.size() > count) {
        const VirtualPad* going = kept_.back().get();
        for (const auto& pad : pads_) {
            if (pad->output == going) {
                undrive(pad->output);
                pad->output = nullptr;
                pad->live = false;
                pad->motors.reset();
            }
        }
        kept_.pop_back();
    }
    VirtualPad::Kind kind = VirtualPad::Kind::Xbox360;
    {
        std::unique_lock lock{mutex_};
        kind = keptKind_.value_or(keptXboxKind(lock));
    }
    while (kept_.size() < count) {
        try {
            kept_.push_back(std::make_unique<VirtualPad>(kind));
        } catch (const std::system_error& failure) {
            lucent::error("gamepad", "cannot keep a virtual pad: {}", failure.what());
            break;
        }
    }
    std::vector<std::filesystem::path> nodes;
    std::string names;
    for (const auto& pad : kept_) {
        nodes.push_back(pad->node());
        names += (names.empty() ? "" : " ") + pad->node().string();
    }
    lucent::info("gamepad", "{} virtual pads kept: {}", kept_.size(), names);
    const std::lock_guard lock{mutex_};
    keptNodes_ = std::move(nodes);
    keptKind_ = kept_.empty() ? std::nullopt : std::optional{kept_.front()->kind()};
    seats_ = kept_;
}

std::vector<std::filesystem::path> EvdevPads::playedKept() const {
    std::vector<std::filesystem::path> nodes;
    for (const auto& seat : seats_) {
        // The first is there with no controller connected, as a game may look only at its start.
        if (nodes.empty() || seat.use_count() > unseated ||
            std::ranges::find(driven_, seat.get()) != driven_.end()) {
            nodes.push_back(seat->node());
        }
    }
    return nodes;
}

void EvdevPads::drive(const VirtualPad* output) {
    driven_.push_back(output);
    if (keptFolder_ && isKept(output)) {
        keptFolder_->show(output->node());
    }
}

void EvdevPads::undrive(const VirtualPad* output) {
    const std::lock_guard lock{mutex_};
    std::erase(driven_, output);
}

bool EvdevPads::isKept(const VirtualPad* output) const {
    return output != nullptr && std::ranges::any_of(kept_, [output](const auto& kept) {
               return kept.get() == output;
           });
}

VirtualPad* EvdevPads::freeKept() const {
    for (const auto& kept : kept_) {
        const bool driven = std::ranges::any_of(pads_, [&kept](const auto& pad) {
            return pad->output == kept.get();
        });
        if (!driven && kept.use_count() == unseated) {
            return kept.get();
        }
    }
    return nullptr;
}

void EvdevPads::wake() const {
    const std::uint64_t one = 1;
    [[maybe_unused]] const auto written = ::write(wake_, &one, sizeof(one));
}

void EvdevPads::scan() {
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator{inputDir_, error}) {
        add(entry.path());
    }
}

void EvdevPads::add(const std::filesystem::path& node, bool joins) {
    if (!node.filename().string().starts_with("event")) {
        return;
    }
    for (const auto& pad : pads_) {
        if ((pad->device && pad->device->node() == node) ||
            (pad->extension && pad->extension->node() == node) ||
            (pad->partner && pad->partner->node() == node) ||
            (pad->camera && pad->camera->node() == node) ||
            (pad->motion && pad->motion->node() == node)) {
            return;
        }
    }
    const auto opened = [&node](const EvdevDevice& held) {
        return held.node() == node;
    };
    if (std::ranges::any_of(loose_, opened)) {
        return;
    }
    if (applied_.remotes == WiiRemoteHold::ToGame && EvdevDevice::wiiRemotePartAt(node)) {
        return;
    }
    std::optional<EvdevDevice> device = EvdevDevice::openPad(node, own_);
    if (!device) {
        // A pad's motion sensors that came after it; one before it is found when it connects.
        if (std::optional<EvdevDevice> motion = EvdevDevice::openMotion(node)) {
            for (const auto& pad : pads_) {
                if (!pad->motion && pad->device && !motion->parent().empty() &&
                    pad->device->parent() == motion->parent()) {
                    lucent::info("gamepad", "{} has motion sensors ({})", pad->name(),
                                 motion->node().string());
                    pad->motion = std::move(motion);
                    return;
                }
            }
        }
        return;
    }
    if (reader_ == PadReader::Service) {
        if (device->servable(own_)) {
            auto pad = std::make_unique<Pad>(std::move(*device), Forwarding::Everything);
            Pad& added = *pad;
            connect(std::move(pad));
            lend(added);
        }
        return;
    }
    if (device->servable(own_) && served()) {
        lucent::info("gamepad", "{} ({}) is read through opensu-pads", device->name(),
                     node.string());
        return;
    }
    if (const std::optional<WiiRemotePart> part = device->wiiRemotePart();
        part && *part != WiiRemotePart::Remote) {
        addPart(std::move(*device));
        return;
    }
    if (!serviceDir_.empty() && !VirtualPad::servedNode(device->phys()).empty()) {
        // A service pad: the shell drives it through the pad it stands for, which it borrows.
        return;
    }
    if (const std::optional<JoyConSide> side = device->joyConSide(); side && joins) {
        // Joined by default: a half finds a lone other half.
        for (const auto& pad : pads_) {
            if (pad->joycon && !pad->partner && pad->joycon->side != *side) {
                setPartner(*pad, std::move(device));
                return;
            }
        }
    }
    auto pad = std::make_unique<Pad>(std::move(*device), Forwarding::Game);
    connect(std::move(pad));
}

PadAxes EvdevPads::axesOf(Pad& pad) {
    return pad.translator.axes();
}

bool EvdevPads::served() const {
    return !serviceDir_.empty() && PadServiceLock::held(serviceDir_);
}

void EvdevPads::connect(std::unique_ptr<Pad> pad) {
    pad->translator.setChords(applied_.chords);
    pad->translator.setForwardMap(applied_.map);
    pad->calibrate(applied_.calibrations);
    pad->pointer.setRange(applied_.pointer);
    if (applied_.rumble) {
        setRumble(*pad, strengthOf(*pad, *applied_.rumble, applied_.strengths));
    }
    lucent::info("gamepad", "controller connected: {} ({})", pad->name(), pad->id());
    findMotion(*pad);
    std::vector<Event> events;
    if (pad->device) {
        std::vector<VirtualPad::UsbId> ids{{pad->device->vendor(), pad->device->product()}};
        const std::lock_guard lock{mutex_};
        connectedIds_[pad->id()] = std::move(ids);
        if (pad->lent && pad->made) {
            lentKinds_.push_back(pad->made->kind());
        }
    }
    if (!apply(*pad, applied_)) {
        missed_ = true;
    }
    std::erase_if(loose_, [this, &pad](EvdevDevice& part) {
        return attach(*pad, part);
    });
    const std::string name = pad->device ? pad->device->name() : pad->name();
    const std::string uniq = pad->device ? pad->device->uniq() : std::string{};
    const JoyCons halves = pad->joycon ? JoyCons::Half : JoyCons::None;
    const PadInfo info{.id = pad->id(),
                       .name = pad->device ? pad->device->shownName() : pad->name(),
                       .uniq = uniq,
                       .calibration = calibrationKey(name, uniq),
                       .joyCons = halves,
                       .ownControls = pad->device && (pad->device->wholeHandheld() ||
                                                      pad->device->shownName() != name)};
    events.push_back(Event{.kind = Event::Kind::Connected, .device = info.name, .source = info.id});
    const PadAxes stand = axesOf(*pad);
    {
        const std::lock_guard lock{mutex_};
        connected_.push_back(info);
        axes_[info.id] = stand;
    }
    publish(events);
    pads_.push_back(std::move(pad));
    reseat_ = true;
}

void EvdevPads::addPart(EvdevDevice part) {
    for (const auto& pad : pads_) {
        if (attach(*pad, part)) {
            return;
        }
    }
    lucent::info("gamepad", "{} ({}) waits for its Wii Remote", part.name(), part.node().string());
    loose_.push_back(std::move(part));
}

bool EvdevPads::attach(Pad& pad, EvdevDevice& part) {
    if (!pad.layout || !pad.device || part.parent().empty() ||
        pad.device->parent() != part.parent()) {
        return false;
    }
    const std::optional<WiiRemotePart> kind = part.wiiRemotePart();
    if ((kind == WiiRemotePart::Nunchuk || kind == WiiRemotePart::Classic) && !pad.extension) {
        setExtension(pad, std::move(part));
        return true;
    }
    if (kind == WiiRemotePart::Camera && !pad.camera) {
        lucent::info("gamepad", "{} ({}) points with its camera", pad.name(), pad.id());
        pad.camera = std::move(part);
        // Dots that hold still after the open are never reported again; the camera's next report
        // says where it points.
        for (const PadEvent& event : pad.camera->state()) {
            if (event.type == EV_ABS) {
                static_cast<void>(pad.pointer.feed(event));
            }
        }
        if (pad.grabbed) {
            static_cast<void>(pad.camera->grab());
        }
        return true;
    }
    return false;
}

void EvdevPads::findMotion(Pad& pad) const {
    if (!pad.device || pad.layout || pad.device->parent().empty()) {
        return;
    }
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator{inputDir_, error}) {
        if (!entry.path().filename().string().starts_with("event") ||
            entry.path() == pad.device->node()) {
            continue;
        }
        std::optional<EvdevDevice> motion = EvdevDevice::openMotion(entry.path());
        if (motion && motion->parent() == pad.device->parent()) {
            lucent::info("gamepad", "{} has motion sensors ({})", pad.name(),
                         motion->node().string());
            pad.motion = std::move(motion);
            return;
        }
    }
}

void EvdevPads::readMotion(Pad& pad, const std::vector<PadEvent>& read) {
    if (!pad.motion) {
        return;
    }
    const EvdevDevice& sensors = *pad.motion;
    for (const PadEvent& event : read) {
        if (event.type == EV_ABS && event.code <= ABS_RZ) {
            const bool gyro = event.code >= ABS_RX;
            const auto axis = static_cast<std::size_t>(event.code - (gyro ? ABS_RX : ABS_X));
            (gyro ? pad.moved.gyro : pad.moved.accel).at(axis) =
                rescaled(event.value, sensors.resolution(event.code),
                         gyro ? gyroPerDegree : accelPerG) -
                (gyro ? pad.gyroRest.at(axis) : 0);
        } else if (event.type == EV_MSC && event.code == MSC_TIMESTAMP) {
            pad.moved.timestampUs = static_cast<std::uint32_t>(event.value);
            pad.stamped = true;
        } else if (event.type == EV_SYN && event.code == SYN_REPORT) {
            if (!std::exchange(pad.stamped, false)) {
                // Sensors without a timestamp are timed as they are read.
                pad.moved.timestampUs = static_cast<std::uint32_t>(
                    std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now().time_since_epoch())
                        .count());
            }
            {
                const std::lock_guard lock{mutex_};
                motions_[pad.id()] = pad.moved;
                turns_[pad.id()].add(pad.moved);
            }
            if (!pad.live || pad.output == nullptr) {
                continue;
            }
            try {
                pad.output->move(pad.moved);
            } catch (const std::system_error& failure) {
                lucent::error("gamepad", "{}: {}", pad.name(), failure.what());
            }
        }
    }
}

std::shared_ptr<VirtualPad> EvdevPads::makeVirtualPad(const Pad& pad, VirtualPad::Kind xbox,
                                                      PadShown shown) const {
    const std::string serves = servesOf(pad);
    std::shared_ptr<VirtualPad> made;
    if (pad.motion) {
        made = makeMotionPad(xbox, shown, serves);
    } else if (shown == PadShown::PlayStation) {
        made = makeDualShock4(serves);
    }
    return made ? made : std::make_shared<VirtualPad>(xbox, serves);
}

std::shared_ptr<VirtualPad> EvdevPads::makeMotionPad(VirtualPad::Kind xbox, PadShown shown,
                                                     const std::string& serves) const {
    if (shown == PadShown::PlayStation) {
        return makeDualShock4(serves);
    }
    try {
        return std::make_shared<VirtualPad>(xbox, serves, true);
    } catch (const std::system_error& failure) {
        lucent::debug("gamepad", "no uinput pad with motion: {}", failure.what());
    }
    if (shown == PadShown::BoundXbox) {
        lucent::warn("gamepad", "a pad's motion is dropped: this kernel gives the pad the emulator "
                                "is bound to none");
        return nullptr;
    }
    std::optional<VirtualPad::Kind> kind;
    {
        const std::unique_lock lock{mutex_};
        kind = VirtualPad::wirelessXboxBeside(connectedUsbIds(lock));
    }
    if (!kind) {
        lucent::warn("gamepad", "a pad's motion is dropped: real pads hold both wireless Xbox ids");
        return nullptr;
    }
    try {
        return std::make_shared<VirtualPad>(*kind, serves);
    } catch (const std::system_error& failure) {
        lucent::warn("gamepad", "a pad's motion is dropped: {}", failure.what());
        return nullptr;
    }
}

std::shared_ptr<VirtualPad> EvdevPads::makeDualShock4(const std::string& serves) const {
    std::optional<VirtualPad::Kind> kind;
    {
        const std::unique_lock lock{mutex_};
        kind = dualShock4Kind(lock);
    }
    if (!kind) {
        lucent::warn("gamepad", "no PlayStation pad: real pads hold both DualShock 4 ids");
        return nullptr;
    }
    try {
        return std::make_shared<VirtualPad>(*kind, serves);
    } catch (const std::system_error& failure) {
        lucent::warn("gamepad", "no PlayStation pad: {}", failure.what());
        return nullptr;
    }
}

bool EvdevPads::suits(VirtualPad::Kind kind, PadShown shown) {
    switch (shown) {
    case PadShown::Xbox:
        return VirtualPad::isXbox(kind);
    case PadShown::BoundXbox:
        return VirtualPad::isXbox(kind) && !VirtualPad::isWireless(kind);
    case PadShown::PlayStation:
        return !VirtualPad::isXbox(kind);
    }
    return true;
}

std::shared_ptr<VirtualPad> EvdevPads::standInFor(Pad& pad, const Wanted& wanted, bool game) const {
    if (!game || suits(pad.made->kind(), wanted.shown)) {
        return pad.made;
    }
    if (!pad.own) {
        try {
            pad.own = makeVirtualPad(pad, wanted.xbox, wanted.shown);
        } catch (const std::system_error& failure) {
            lucent::error("gamepad", "{} keeps its own kind of pad: {}", pad.name(),
                          failure.what());
            return pad.made;
        }
    }
    return pad.own;
}

std::string EvdevPads::servesOf(const Pad& pad) const {
    if (reader_ != PadReader::Service || !pad.device) {
        return {};
    }
    return pad.device->node().filename().string();
}

std::vector<VirtualPad::UsbId>
EvdevPads::connectedUsbIds(const std::unique_lock<std::mutex>& /*held*/) const {
    std::vector<VirtualPad::UsbId> ids;
    if (foreign_) {
        ids = *foreign_;
    }
    for (const auto& [id, usb] : connectedIds_) {
        ids.insert(ids.end(), usb.begin(), usb.end());
    }
    return ids;
}

VirtualPad::Kind EvdevPads::xboxKind(const std::unique_lock<std::mutex>& held) const {
    std::vector<VirtualPad::UsbId> taken = connectedUsbIds(held);
    if (keptKind_) {
        taken.push_back(VirtualPad::idOf(*keptKind_));
    }
    if (const std::optional<VirtualPad::Kind> kind = VirtualPad::xboxBeside(taken)) {
        return *kind;
    }
    lucent::warn("gamepad", "real pads hold every Xbox id: a game may see them beside its own");
    return VirtualPad::Kind::Xbox360;
}

VirtualPad::Kind EvdevPads::keptXboxKind(const std::unique_lock<std::mutex>& held) const {
    std::vector<VirtualPad::UsbId> taken = connectedUsbIds(held);
    for (const VirtualPad::Kind lent : lentKinds_) {
        taken.push_back(VirtualPad::idOf(lent));
    }
    if (const std::optional<VirtualPad::Kind> kind = VirtualPad::keptBeside(taken)) {
        return *kind;
    }
    lucent::warn("gamepad",
                 "too few Xbox ids are free: a game may see the kept pads beside its own");
    return xboxKind(held);
}

std::optional<VirtualPad::Kind>
EvdevPads::dualShock4Kind(const std::unique_lock<std::mutex>& held) const {
    return VirtualPad::dualShock4Beside(connectedUsbIds(held));
}

void EvdevPads::setExtension(Pad& pad, std::optional<EvdevDevice> extension) {
    pad.extension = std::move(extension);
    if (pad.extension && pad.grabbed) {
        static_cast<void>(pad.extension->grab());
    }
    relayout(pad);
}

void EvdevPads::setPartner(Pad& pad, std::optional<EvdevDevice> partner) {
    if (!pad.joycon) {
        return;
    }
    if (pad.live) {
        write(pad, pad.translator.rest());
    }
    pad.partner = std::move(partner);
    pad.joycon->partnerHeld = {};
    if (pad.partner && pad.grabbed) {
        static_cast<void>(pad.partner->grab());
    }
    pad.joycon->layout =
        pad.partner ? JoyConLayout::joined() : JoyConLayout::sideways(pad.joycon->side);
    pad.restart(applied_.chords, applied_.map, applied_.calibrations);
    if (pad.live) {
        write(pad, pad.translator.resume());
    }
    lucent::info("gamepad", "{} ({}) {}", pad.name(), pad.id(),
                 pad.partner ? "joined with " + pad.partner->name() : std::string{"held sideways"});
    const std::string id = pad.id();
    const PadAxes stand = axesOf(pad);
    const std::lock_guard lock{mutex_};
    axes_[id] = stand;
    if (const auto info = std::ranges::find(connected_, id, &PadInfo::id);
        info != connected_.end()) {
        info->joyCons = pad.partner ? JoyCons::Joined : JoyCons::Half;
    }
}

void EvdevPads::joinJoyCons(const std::string& id, bool joined) {
    {
        const std::lock_guard lock{mutex_};
        joyConAsks_.push_back(JoyConAsk{.id = id, .joined = joined});
    }
    wake();
}

void EvdevPads::splitJoyCons(Pad& pad) {
    if (!pad.partner || !pad.joycon) {
        return;
    }
    const std::filesystem::path other = pad.partner->node();
    pad.joycon->held = {};
    setPartner(pad, std::nullopt);
    add(other, false);
}

void EvdevPads::joinJoyCons(Pad& half, std::vector<Event>& events) {
    if (!half.joycon) {
        return;
    }
    const auto other = std::ranges::find_if(pads_, [side = half.joycon->side](const auto& pad) {
        return pad->joycon && !pad->partner && pad->joycon->side != side;
    });
    if (other == pads_.end()) {
        return;
    }
    const std::optional<EvdevDevice>& found = (*other)->device;
    if (!found) {
        return;
    }
    half.joycon->held = {};
    const std::filesystem::path node = found->node();
    drop(static_cast<std::size_t>(other - pads_.begin()), events);
    std::optional<EvdevDevice> device = EvdevDevice::openPad(node, own_);
    if (device) {
        setPartner(half, std::move(device));
    }
}

void EvdevPads::changeJoyCons(std::vector<Event>& events) {
    std::vector<JoyConAsk> asks;
    {
        const std::lock_guard lock{mutex_};
        asks.swap(joyConAsks_);
    }
    std::array<bool, 2> shoulders{};
    for (const auto& pad : pads_) {
        if (!pad->joycon) {
            continue;
        }
        if (pad->partner && (pad->joycon->held.rail() || pad->joycon->partnerHeld.rail())) {
            asks.push_back(JoyConAsk{.id = pad->id(), .joined = false});
        } else if (!pad->partner && pad->joycon->held.shoulder()) {
            shoulders.at(static_cast<std::size_t>(pad->joycon->side)) = true;
            if (shoulders[0] && shoulders[1]) {
                asks.push_back(JoyConAsk{.id = pad->id(), .joined = true});
            }
        }
    }
    for (const JoyConAsk& ask : asks) {
        const auto found = std::ranges::find_if(pads_, [&ask](const auto& pad) {
            return pad->joycon && pad->id() == ask.id;
        });
        if (found == pads_.end() || ask.joined == (*found)->partner.has_value()) {
            continue;
        }
        if (ask.joined) {
            joinJoyCons(**found, events);
        } else {
            splitJoyCons(**found);
        }
    }
}

void EvdevPads::relayout(Pad& pad) {
    if (pad.live) {
        write(pad, pad.translator.rest());
    }
    pad.layout = pad.layoutNow();
    pad.restart(applied_.chords, applied_.map, applied_.calibrations);
    if (pad.live) {
        write(pad, pad.translator.resume());
    }
    const std::optional<WiiRemotePart> extension =
        pad.layout ? pad.layout->extension() : std::nullopt;
    lucent::info("gamepad", "{} ({}) {}", pad.name(), pad.id(),
                 extension == WiiRemotePart::Classic   ? "read as its Classic Controller"
                 : extension == WiiRemotePart::Nunchuk ? "held upright with its Nunchuk"
                                                       : "held sideways");
    const std::lock_guard lock{mutex_};
    axes_[pad.id()] = axesOf(pad);
}

void EvdevPads::openSlots() {
    if (!barSlots_ || applied_.remotes == WiiRemoteHold::ToGame) {
        return;
    }
    for (const device::BarSlot& found : device::findWiiRemotes(*barSlots_).barSlots) {
        if (std::ranges::any_of(slots_, [&found](const auto& open) {
                return open->node() == found.node;
            })) {
            continue;
        }
        try {
            slots_.push_back(std::make_unique<WiiSlot>(found.node, found.index));
        } catch (const std::system_error& failure) {
            if (refusedSlots_.insert(found.node).second) {
                lucent::info("gamepad", "DolphinBar slot {} is not read: {}", found.index + 1,
                             failure.what());
            }
            continue;
        }
        refusedSlots_.erase(found.node);
        lucent::info("gamepad", "DolphinBar slot {} ({}) opened", found.index + 1,
                     found.node.string());
        static_cast<void>(slots_.back()->ask());
    }
}

void EvdevPads::askSlots(std::vector<Event>& events) {
    asked_ = std::chrono::steady_clock::now();
    for (const auto& slot : slots_) {
        const bool had = slot->remote();
        if (slot->ask() || !had) {
            continue;
        }
        const auto pad = std::ranges::find(pads_, slot.get(), &Pad::slot);
        if (pad != pads_.end()) {
            drop(static_cast<std::size_t>(pad - pads_.begin()), events);
        }
    }
}

EvdevPads::Pad* EvdevPads::padOf(const WiiSlot& slot) const {
    const auto pad = std::ranges::find(pads_, &slot, &Pad::slot);
    return pad != pads_.end() ? pad->get() : nullptr;
}

void EvdevPads::drop(std::size_t index, std::vector<Event>& events) {
    Pad& pad = *pads_[index];
    lucent::info("gamepad", "controller disconnected: {}", pad.name());
    if (pad.live) {
        write(pad, pad.translator.rest());
    }
    const std::string id = pad.id();
    if (pad.camera) {
        events.push_back(Event{
            .kind = Event::Kind::Pointer, .device = pad.name(), .source = id, .onScreen = false});
    }
    const std::string shown = pad.device ? pad.device->shownName() : pad.name();
    events.push_back(Event{.kind = Event::Kind::Disconnected, .device = shown, .source = id});
    if (pad.lent && session_ && pad.device) {
        static_cast<void>(session_->sendGone(pad.device->node().filename().string()));
    }
    undrive(pad.output);
    {
        const std::lock_guard lock{mutex_};
        std::erase_if(connected_, [&id](const PadInfo& info) {
            return info.id == id;
        });
        axes_.erase(id);
        motions_.erase(id);
        turns_.erase(id);
        pulls_.erase(id);
        connectedIds_.erase(id);
        if (pad.lent && pad.made && reader_ == PadReader::Shell) {
            if (const auto kind = std::ranges::find(lentKinds_, pad.made->kind());
                kind != lentKinds_.end()) {
                lentKinds_.erase(kind);
            }
        }
    }
    pads_.erase(pads_.begin() + static_cast<std::ptrdiff_t>(index));
    reseat_ = true;
}

void EvdevPads::setSessionUser(uid_t user) noexcept {
    sessionUser_ = user;
}

void EvdevPads::handOver(const pollfd& lender, const pollfd& session, std::vector<Event>& events) {
    if (lender.revents != 0 && lender_) {
        if (std::optional<PadHandoverSession> asked = lender_->accept(sessionUser_.load())) {
            if (session_) {
                lucent::warn("gamepad", "a second pad session is refused: one is open");
            } else {
                session_ = std::move(asked);
                lucent::info("gamepad", "the seat's openSU borrows the controllers");
                lendAll();
            }
        }
    }
    if (session_ && session.revents != 0 && !session_->receive()) {
        reclaimAll();
    }
    if (reader_ != PadReader::Shell || serviceDir_.empty()) {
        return;
    }
    if (borrowed_ && session.revents != 0) {
        takeLent(events);
    }
    if (!borrowed_ && std::chrono::steady_clock::now() >= borrowAt_) {
        borrowAt_ = std::chrono::steady_clock::now() + borrowEvery;
        if (served()) {
            borrowed_ = borrowPads(serviceDir_);
            if (borrowed_) {
                lucent::info("gamepad", "the controllers are read through opensu-pads");
            }
        }
    }
}

void EvdevPads::lendAll() {
    for (const auto& pad : pads_) {
        lend(*pad);
    }
}

void EvdevPads::lend(Pad& pad) {
    if (reader_ != PadReader::Service || !session_ || pad.lent || !pad.device || !pad.made) {
        return;
    }
    PadHandoverSession& session = *session_;
    const EvdevDevice& device = *pad.device;
    VirtualPad& made = *pad.made;
    // The shell resumes it from the pad's present state.
    if (pad.live) {
        write(pad, pad.translator.rest());
        made.still();
        pad.live = false;
    }
    pad.motors.reset();
    const std::string node = device.node().filename().string();
    const auto duplicate = [](int fd) {
        return OwnedFd{::fcntl(fd, F_DUPFD_CLOEXEC, 0)};
    };
    bool sent = session.send({.role = LentRole::Pad,
                              .node = node,
                              .kind = 0,
                              .outputNode = {},
                              .fd = duplicate(device.fd())});
    // Opened for the shell alone, so the motors stop when it closes them.
    OwnedFd motors{::open(device.node().c_str(), O_RDWR | O_NONBLOCK | O_CLOEXEC)};
    if (sent && motors) {
        sent = session.send({.role = LentRole::Motors,
                             .node = node,
                             .kind = 0,
                             .outputNode = {},
                             .fd = std::move(motors)});
    }
    if (sent && pad.motion) {
        sent = session.send({.role = LentRole::Motion,
                             .node = node,
                             .kind = 0,
                             .outputNode = pad.motion->node(),
                             .fd = duplicate(pad.motion->fd())});
    }
    if (const int motionNode = made.lendMotion(); sent && motionNode >= 0) {
        sent = session.send({.role = LentRole::OutputMotion,
                             .node = node,
                             .kind = 0,
                             .outputNode = {},
                             .fd = OwnedFd{motionNode}});
    }
    if (sent) {
        sent = session.send({.role = LentRole::Output,
                             .node = node,
                             .kind = static_cast<std::uint8_t>(made.kind()),
                             .outputNode = made.node(),
                             .fd = OwnedFd{made.lend()}});
        pad.lent = true;
    }
    if (!sent) {
        reclaimAll();
    }
}

void EvdevPads::reclaimAll() {
    lucent::info("gamepad", "the controllers are opensu-pads' own again");
    session_.reset();
    for (const auto& pad : pads_) {
        if (!pad->lent) {
            continue;
        }
        pad->lent = false;
        if (pad->made) {
            pad->made->reclaim();
        }
        pad->restart(applied_.chords, applied_.map, applied_.calibrations);
        if (pad->output != nullptr) {
            write(*pad, pad->translator.resume());
            pad->live = true;
        }
    }
}

void EvdevPads::takeLent(std::vector<Event>& events) {
    if (!borrowed_) {
        return;
    }
    std::optional<std::vector<LentDevice>> received = borrowed_->receive();
    if (!received) {
        lucent::info("gamepad", "opensu-pads ended the pad session");
        borrowed_.reset();
        arriving_.clear();
        for (std::size_t i = pads_.size(); i-- > 0;) {
            if (pads_[i]->lent) {
                drop(i, events);
            }
        }
        return;
    }
    for (LentDevice& device : *received) {
        const std::filesystem::path node = inputDir_ / device.node;
        if (!device.fd) {
            arriving_.erase(device.node);
            const auto pad = std::ranges::find_if(pads_, [&node](const auto& held) {
                return held->lent && held->device && held->device->node() == node;
            });
            if (pad != pads_.end()) {
                drop(static_cast<std::size_t>(pad - pads_.begin()), events);
            }
            continue;
        }
        try {
            if (device.role == LentRole::Pad) {
                auto pad =
                    std::make_unique<Pad>(EvdevDevice{device.fd.release(), node}, Forwarding::Game);
                pad->lent = true;
                arriving_[device.node] = std::move(pad);
                continue;
            }
            const auto arriving = arriving_.find(device.node);
            if (arriving == arriving_.end()) {
                continue;
            }
            Pad& pad = *arriving->second;
            if (device.role == LentRole::Motors) {
                pad.motorsFd = std::move(device.fd);
            } else if (device.role == LentRole::Motion) {
                pad.motion.emplace(device.fd.release(), device.outputNode);
            } else if (device.role == LentRole::OutputMotion) {
                pad.madeMotionFd = std::move(device.fd);
            } else {
                pad.made = std::make_shared<VirtualPad>(static_cast<VirtualPad::Kind>(device.kind),
                                                        device.fd.release(), device.outputNode,
                                                        pad.madeMotionFd.release());
                std::unique_ptr<Pad> lent = std::move(arriving->second);
                arriving_.erase(arriving);
                connect(std::move(lent));
            }
        } catch (const std::system_error& failure) {
            lucent::warn("gamepad", "a controller opensu-pads lent cannot be read: {}",
                         failure.what());
        }
    }
}

void EvdevPads::regrab() {
    regrabAt_ = std::chrono::steady_clock::now() + regrabEvery;
    for (const auto& pad : pads_) {
        if (pad->elsewhere) {
            static_cast<void>(apply(*pad, applied_));
        }
    }
}

void EvdevPads::letGoOfWiiRemotes() {
    std::vector<Event> events;
    for (std::size_t i = pads_.size(); i-- > 0;) {
        if (pads_[i]->layout) {
            lucent::info("gamepad", "{} ({}) is left to the game", pads_[i]->name(),
                         pads_[i]->id());
            drop(i, events);
        }
    }
    loose_.clear();
    if (!slots_.empty()) {
        lucent::info("gamepad", "{} DolphinBar slots are left to the game", slots_.size());
    }
    slots_.clear();
    publish(events);
}

bool EvdevPads::applyLent(Pad& pad, const Wanted& wanted) {
    // The service's grab, on the descriptor it lent, holds it in every claim; the service pad is
    // its pad in every claim, the guest's seat taking its place for the first pad.
    pad.grabbed = true;
    const bool first = !pads_.empty() && &pad == pads_.front().get();
    const bool game = wanted.claim == Claim::Game || wanted.claim == Claim::Away;
    if (!pad.seat) {
        pad.seat = standInFor(pad, wanted, game);
    }
    VirtualPad* const standIn = pad.seat.get();
    VirtualPad* output = first && game && wanted.seat ? wanted.seat.get() : standIn;
    if (output == standIn && game && wanted.kept == KeptPads::Read) {
        // A Steam launch reads only the kept pads; with the mutex, so a guest's seat and a
        // controller never take the same pad.
        const std::lock_guard lock{mutex_};
        if (VirtualPad* kept = isKept(pad.output) ? pad.output : freeKept(); kept != nullptr) {
            output = kept;
        }
    }
    const Forwarding forwarding =
        wanted.claim == Claim::Game ? Forwarding::Game : Forwarding::Everything;
    if (output != pad.output || forwarding != pad.translator.forwarding()) {
        if (pad.live) {
            write(pad, pad.translator.rest());
            if (pad.output != nullptr) {
                pad.output->still();
            }
            pad.live = false;
        }
        if (output != pad.output) {
            undrive(pad.output);
            pad.motors.reset();
            pad.output = output;
            const std::lock_guard lock{mutex_};
            drive(pad.output);
        }
        pad.translator.setForwarding(forwarding);
    }
    const bool lent = wanted.lent && first;
    if (lent) {
        const std::lock_guard lock{mutex_};
        lentPad_ = pad.seat;
    }
    // Under Shell the menus have it; under Free and Away every program reads it whole.
    const bool live =
        wanted.claim != Claim::Shell && !(wanted.claim == Claim::Game && wanted.blocked) && !lent;
    if (live != pad.live) {
        write(pad, live ? pad.translator.resume() : pad.translator.rest());
        if (!live && pad.output != nullptr) {
            // Its last turn must not go on while the menus have it.
            pad.output->still();
        }
        pad.live = live;
    }
    return true;
}

bool EvdevPads::apply(Pad& pad, const Wanted& wanted) {
    if (pad.lent && reader_ == PadReader::Shell) {
        return applyLent(pad, wanted);
    }
    const bool grab = wanted.claim == Claim::Shell || wanted.claim == Claim::Game;
    bool held = true;
    if (grab && !pad.grabbed) {
        // Nothing grabs a hidraw node; the bar's slot is openSU's while it is open.
        const EvdevDevice::Grab result = pad.device ? pad.device->grab() : EvdevDevice::Grab::Held;
        pad.grabbed = result == EvdevDevice::Grab::Held;
        const bool elsewhere = result == EvdevDevice::Grab::Elsewhere;
        if (elsewhere != pad.elsewhere) {
            lucent::info("gamepad", "{} ({}) is {}", pad.name(), pad.id(),
                         elsewhere ? "held by another reader" : "free");
        }
        pad.elsewhere = elsewhere;
        held = result != EvdevDevice::Grab::Failed;
        for (std::optional<EvdevDevice>* part : {&pad.extension, &pad.camera, &pad.partner}) {
            if (pad.grabbed && *part) {
                static_cast<void>((*part)->grab());
            }
        }
    } else if (!grab && pad.grabbed) {
        for (std::optional<EvdevDevice>* part :
             {&pad.device, &pad.extension, &pad.camera, &pad.partner}) {
            if (*part) {
                (*part)->ungrab();
            }
        }
        pad.grabbed = false;
    }
    const bool drove = pad.output != nullptr;
    const bool virtualPad =
        (wanted.claim == Claim::Game || wanted.claim == Claim::Away) && !pad.elsewhere;
    const bool playsKept = isKept(pad.output);
    const bool first = !pads_.empty() && &pad == pads_.front().get();
    const bool wrongSide =
        pad.output != nullptr &&
        (pad.output == wanted.seat.get() ? !first : playsKept != (wanted.kept == KeptPads::Read));
    if (!virtualPad || wrongSide) {
        // A kept pad outlives this claim, so it must not keep the last press.
        if (pad.live) {
            write(pad, pad.translator.rest());
        }
        undrive(pad.output);
        pad.output = nullptr;
        pad.made.reset();
        pad.live = false;
        pad.motors.reset();
    }
    if (virtualPad && pad.output == nullptr) {
        if (wanted.kept == KeptPads::Read) {
            // With the mutex, so a guest's seat and a controller never take the same pad.
            const std::lock_guard lock{mutex_};
            pad.output = freeKept();
            if (pad.output != nullptr) {
                drive(pad.output);
            }
        }
        if (pad.output == nullptr) {
            try {
                pad.made = makeVirtualPad(pad, wanted.xbox, wanted.shown);
            } catch (const std::system_error& failure) {
                lucent::error("gamepad", "cannot give {} a virtual pad: {}", pad.name(),
                              failure.what());
                return false;
            }
            pad.output = pad.made.get();
        }
    }
    if (virtualPad && first && wanted.seat && pad.output != wanted.seat.get()) {
        if (pad.live) {
            write(pad, pad.translator.rest());
            pad.live = false;
        }
        undrive(pad.output);
        pad.made.reset();
        pad.motors.reset();
        pad.output = wanted.seat.get();
        const std::lock_guard lock{mutex_};
        drive(pad.output);
        lucent::info("gamepad", "{} plays a guest's seat", pad.name());
    }
    if ((pad.output != nullptr) != drove) {
        setRumble(pad, strengthOf(pad, wanted.rumble.value_or(100), wanted.strengths));
    }
    const bool lent = wanted.lent && first;
    if (lent && pad.output != nullptr) {
        const auto kept = std::ranges::find(kept_, pad.output, &std::shared_ptr<VirtualPad>::get);
        const std::lock_guard lock{mutex_};
        lentPad_ = kept != kept_.end() ? *kept : pad.made;
    }
    const bool live = pad.output && wanted.claim == Claim::Game && !wanted.blocked && !lent;
    if (live != pad.live) {
        write(pad, live ? pad.translator.resume() : pad.translator.rest());
        pad.live = live;
    }
    lucent::debug("gamepad", "{}: grabbed {}, virtual pad {}", pad.name(), pad.grabbed,
                  pad.output != nullptr);
    return held;
}

void EvdevPads::write(Pad& pad, const std::vector<PadEvent>& events) {
    if (!pad.output) {
        return;
    }
    std::vector<PadEvent> padEvents;
    std::vector<PadEvent> keyEvents;
    for (const PadEvent& event : events) {
        if (event.type == EV_SYN) {
            // Each device's report closes where the batch's does.
            for (std::vector<PadEvent>* batch : {&padEvents, &keyEvents}) {
                if (!batch->empty() && batch->back().type != EV_SYN) {
                    batch->push_back(event);
                }
            }
        } else if (event.type == EV_KEY && event.code < BTN_MISC) {
            keyEvents.push_back(event);
        } else {
            padEvents.push_back(event);
        }
    }
    if (!keyEvents.empty() && keyEvents.back().type != EV_SYN) {
        keyEvents.push_back(PadEvent{EV_SYN, SYN_REPORT, 0});
    }
    // A virtual device that cannot be written is a uinput failure the game cannot recover from
    // either; the pad stays held and the game sees it stop.
    try {
        pad.output->write(padEvents);
        if (keyboard_ && !keyEvents.empty()) {
            keyboard_->write(keyEvents);
        }
    } catch (const std::system_error& failure) {
        lucent::error("gamepad", "{}: {}", pad.name(), failure.what());
    }
}

void EvdevPads::publish(std::vector<Event>& events) {
    // The service's controls have no reader.
    if (events.empty() || reader_ == PadReader::Service) {
        return;
    }
    const std::lock_guard lock{mutex_};
    events_.insert(events_.end(), std::make_move_iterator(events.begin()),
                   std::make_move_iterator(events.end()));
}

void EvdevPads::run(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        arrange();
        if (std::exchange(reseat_, false) && reader_ == PadReader::Shell) {
            applyAll(applied_);
        }
        std::vector<pollfd> fds;
        fds.push_back(pollfd{wake_, POLLIN, 0});
        fds.push_back(pollfd{watch_, POLLIN, 0});
        // What each polled descriptor after the first two is: a pad's device, extension or
        // camera, a part waiting for its remote, a bar's slot, or a virtual pad's rumble.
        struct Polled {
            std::size_t index;
            enum class Kind : std::uint8_t {
                Device,
                Extension,
                Partner,
                Camera,
                Motion,
                Loose,
                Slot,
                Rumble
            } kind;
        };
        std::vector<Polled> polled;
        // Every virtual pad, driven or not: a game waits on its effect uploads until answered.
        std::vector<VirtualPad*> rumbling;
        rumbling.reserve(kept_.size() + pads_.size());
        for (const auto& kept : kept_) {
            rumbling.push_back(kept.get());
        }
        for (const auto& pad : pads_) {
            // A pad lent to the shell has its motors answered there.
            if (pad->made && !(pad->lent && reader_ == PadReader::Service)) {
                rumbling.push_back(pad->made.get());
            }
            if (pad->own) {
                rumbling.push_back(pad->own.get());
            }
        }
        for (std::size_t i = 0; i < rumbling.size(); ++i) {
            fds.push_back(pollfd{rumbling[i]->rumbleFd(), POLLIN, 0});
            polled.push_back({i, Polled::Kind::Rumble});
        }
        for (std::size_t i = 0; i < pads_.size(); ++i) {
            if (pads_[i]->lent && reader_ == PadReader::Service) {
                // The shell reads it; polled for nothing, a hangup still shows it leave.
                if (pads_[i]->device) {
                    fds.push_back(pollfd{pads_[i]->device->fd(), 0, 0});
                    polled.push_back({i, Polled::Kind::Device});
                }
                continue;
            }
            if (pads_[i]->device) {
                fds.push_back(pollfd{pads_[i]->device->fd(), POLLIN, 0});
                polled.push_back({i, Polled::Kind::Device});
            }
            if (pads_[i]->extension) {
                fds.push_back(pollfd{pads_[i]->extension->fd(), POLLIN, 0});
                polled.push_back({i, Polled::Kind::Extension});
            }
            if (pads_[i]->partner) {
                fds.push_back(pollfd{pads_[i]->partner->fd(), POLLIN, 0});
                polled.push_back({i, Polled::Kind::Partner});
            }
            if (pads_[i]->camera) {
                fds.push_back(pollfd{pads_[i]->camera->fd(), POLLIN, 0});
                polled.push_back({i, Polled::Kind::Camera});
            }
            if (pads_[i]->motion) {
                fds.push_back(pollfd{pads_[i]->motion->fd(), POLLIN, 0});
                polled.push_back({i, Polled::Kind::Motion});
            }
        }
        for (std::size_t i = 0; i < loose_.size(); ++i) {
            fds.push_back(pollfd{loose_[i].fd(), POLLIN, 0});
            polled.push_back({i, Polled::Kind::Loose});
        }
        for (std::size_t i = 0; i < slots_.size(); ++i) {
            fds.push_back(pollfd{slots_[i]->fd(), POLLIN, 0});
            polled.push_back({i, Polled::Kind::Slot});
        }
        // The session's descriptors, after every polled one.
        const std::size_t handover = fds.size();
        fds.push_back(pollfd{lender_ ? lender_->fd() : -1, POLLIN, 0});
        fds.push_back(pollfd{session_    ? session_->fd()
                             : borrowed_ ? borrowed_->fd()
                                         : -1,
                             POLLIN, 0});
        std::optional<std::chrono::steady_clock::time_point> wakeAt;
        if (!slots_.empty()) {
            const auto asking = asked_ + askEvery;
            wakeAt = wakeAt ? std::min(*wakeAt, asking) : asking;
        }
        if (reader_ == PadReader::Service && std::ranges::any_of(pads_, [](const auto& pad) {
                return pad->elsewhere;
            })) {
            wakeAt = wakeAt ? std::min(*wakeAt, regrabAt_) : regrabAt_;
        }
        if (reader_ == PadReader::Shell && !borrowed_ && !serviceDir_.empty()) {
            wakeAt = wakeAt ? std::min(*wakeAt, borrowAt_) : borrowAt_;
        }
        for (const auto& pad : pads_) {
            // A tap's press lets go on time, with nothing read.
            if (const auto ends = pad->translator.tapEnds()) {
                wakeAt = wakeAt ? std::min(*wakeAt, *ends) : *ends;
            }
        }
        int timeout = -1;
        if (wakeAt) {
            const auto due = *wakeAt - std::chrono::steady_clock::now();
            // Rounded up, so the wait never ends just before the step is due.
            timeout = static_cast<int>(std::max<std::chrono::milliseconds::rep>(
                0, std::chrono::ceil<std::chrono::milliseconds>(due).count()));
        }
        if (::poll(fds.data(), fds.size(), timeout) < 0 && errno != EINTR) {
            lucent::error("gamepad", "poll: {}", std::generic_category().message(errno));
            // Nothing is read from here on; a waiting hold() is answered with nothing held.
            const std::lock_guard lock{mutex_};
            appliedSerial_ = UINT64_MAX;
            appliedMissed_ = true;
            appliedChanged_.notify_all();
            return;
        }
        std::uint64_t count = 0;
        [[maybe_unused]] const auto drained = ::read(wake_, &count, sizeof(count));
        // Before the claim applies, which may end the virtual pads polled.
        for (std::size_t at = 0; at < polled.size(); ++at) {
            if (polled[at].kind == Polled::Kind::Rumble && fds[at + 2].revents != 0) {
                forwardRumble(*rumbling[polled[at].index]);
            }
        }

        Wanted wanted;
        std::vector<AskedRumble> askedRumble;
        std::vector<std::string> guideTaps;
        {
            const std::lock_guard lock{mutex_};
            wanted = wanted_;
            askedRumble.swap(askedRumble_);
            guideTaps.swap(guideTaps_);
        }
        for (const AskedRumble& asked : askedRumble) {
            playAsked(asked);
        }
        if (wanted.order != applied_.order || wanted.lead != applied_.lead) {
            applied_.order = wanted.order;
            applied_.lead = wanted.lead;
            if (arrange()) {
                // They index the pads as they stood.
                polled.clear();
            }
        }
        const bool remotesChanged = wanted.remotes != applied_.remotes;
        if (remotesChanged && wanted.remotes == WiiRemoteHold::ToGame) {
            // Before the claim, so no remote is grabbed or given a virtual pad for the game.
            letGoOfWiiRemotes();
            polled.clear();
        }
        if (wanted.chords != applied_.chords) {
            for (const auto& pad : pads_) {
                pad->translator.setChords(wanted.chords);
            }
        }
        if (wanted.map != applied_.map) {
            // Before a hold, so a new virtual pad resumes from the mapped state.
            for (const auto& pad : pads_) {
                const std::vector<PadEvent> changes = pad->translator.setForwardMap(wanted.map);
                if (pad->live && !changes.empty()) {
                    write(*pad, changes);
                }
            }
            if (wanted.map.pressesKeys() && foreign_) {
                // The compositor would type them into the desktop's own focused window.
                lucent::info("gamepad", "a hidden run presses none of the mapping's keys");
            } else if (wanted.map.pressesKeys() && !keyboard_) {
                try {
                    keyboard_ = std::make_unique<VirtualKeyboard>();
                    lucent::info("gamepad", "the mapping presses keys: {} made",
                                 VirtualKeyboard::name);
                } catch (const std::system_error& failure) {
                    lucent::error("gamepad", "the mapping's keys reach no game: {}",
                                  failure.what());
                }
            }
        }
        if (wanted.calibrations != applied_.calibrations) {
            for (const auto& pad : pads_) {
                pad->calibrate(wanted.calibrations);
            }
        }
        if (wanted.pointer != applied_.pointer) {
            for (const auto& pad : pads_) {
                pad->pointer.setRange(wanted.pointer);
            }
        }
        if (wanted.rumble &&
            (wanted.rumble != applied_.rumble || wanted.strengths != applied_.strengths)) {
            for (const auto& pad : pads_) {
                setRumble(*pad, strengthOf(*pad, *wanted.rumble, wanted.strengths));
            }
        }
        const bool keepChanged = wanted.keep != applied_.keep;
        if (keepChanged) {
            keep(wanted.keep);
        }
        if (keepChanged || wanted.claim != applied_.claim || wanted.blocked != applied_.blocked ||
            wanted.lent != applied_.lent || wanted.seat != applied_.seat ||
            (reseat_ && reader_ == PadReader::Shell)) {
            reseat_ = false;
            applyAll(wanted);
        }
        applied_ = wanted;
        // After the claim and the block, which the ask may have just lifted.
        for (const std::string& source : guideTaps) {
            const auto pad = std::ranges::find_if(pads_, [&source](const auto& each) {
                return source.empty() || each->id() == source;
            });
            if (pad != pads_.end() && (*pad)->live) {
                std::vector<PadEvent> forward;
                (*pad)->translator.tapGuide(ChordGate::Clock::now(), forward);
                write(**pad, forward);
            }
        }
        if (reader_ == PadReader::Service && std::chrono::steady_clock::now() >= regrabAt_) {
            regrab();
        }
        if (remotesChanged && wanted.remotes == WiiRemoteHold::AsPads) {
            // The game is over: the remotes are pads again, under the claim now in force.
            scan();
            openSlots();
            polled.clear();
        }
        {
            const std::lock_guard lock{mutex_};
            appliedSerial_ = wanted.serial;
            appliedMissed_ = missed_;
            const VirtualPad* first = pads_.empty() ? nullptr : pads_.front()->output;
            appliedMotion_ =
                first != nullptr && VirtualPad::isXbox(first->kind()) && first->hasMotion();
        }
        appliedChanged_.notify_all();

        std::vector<Event> events;
        const ChordGate::Clock::time_point now = ChordGate::Clock::now();
        // Pads first: `polled` indexes pads_, loose_ and slots_ as they were polled, before any
        // is removed; pads made meanwhile go at the end.
        std::vector<std::size_t> gone;
        std::vector<std::size_t> extensionGone;
        std::vector<std::size_t> partnerGone;
        std::vector<std::size_t> cameraGone;
        std::vector<std::size_t> motionGone;
        std::vector<std::size_t> looseGone;
        std::vector<std::size_t> slotsGone;
        for (std::size_t at = 0; at < polled.size(); ++at) {
            const pollfd& fd = fds[at + 2];
            if (fd.revents == 0) {
                continue;
            }
            const bool hungUp =
                (static_cast<unsigned>(fd.revents) & unsigned{POLLHUP | POLLERR}) != 0U;
            const Polled& source = polled[at];
            if (source.kind == Polled::Kind::Rumble) {
                continue;
            }
            std::vector<PadEvent> read;
            if (source.kind == Polled::Kind::Loose) {
                // Read only to notice it leave.
                if (!loose_[source.index].read(read) || hungUp) {
                    looseGone.push_back(source.index);
                }
                continue;
            }
            if (source.kind == Polled::Kind::Slot) {
                WiiSlot& slot = *slots_[source.index];
                const std::optional<WiiRemotePart> plugged = slot.extension();
                std::vector<WiiPartEvent> reports;
                if (!slot.read(reports) || hungUp) {
                    slotsGone.push_back(source.index);
                    continue;
                }
                Pad* pad = padOf(slot);
                if (pad == nullptr) {
                    if (slot.remote()) {
                        // Made from the slot's state, which these reports already are.
                        connect(std::make_unique<Pad>(slot));
                    }
                    continue;
                }
                if (slot.extension() != plugged) {
                    relayout(*pad);
                    continue;
                }
                std::vector<PadEvent> forward;
                const std::size_t before = events.size();
                for (const PadEvent& event : pad->translatable(reports)) {
                    pad->translator.translate(event, forward, events, now);
                }
                for (std::size_t i = before; i < events.size(); ++i) {
                    events[i].source = pad->id();
                }
                {
                    const std::lock_guard lock{mutex_};
                    axes_[pad->id()] = axesOf(*pad);
                }
                if (pad->live) {
                    write(*pad, forward);
                }
                continue;
            }
            Pad& pad = *pads_[source.index];
            if (source.kind == Polled::Kind::Motion) {
                if (!pad.motion->read(read) || hungUp) {
                    motionGone.push_back(source.index);
                    continue;
                }
                readMotion(pad, read);
                continue;
            }
            if (source.kind == Polled::Kind::Camera) {
                if (!pad.camera->read(read) || hungUp) {
                    cameraGone.push_back(source.index);
                    continue;
                }
                for (const PadEvent& event : read) {
                    if (const std::optional<WiiAim> aim = pad.pointer.feed(event)) {
                        events.push_back(Event{.kind = Event::Kind::Pointer,
                                               .device = pad.name(),
                                               .source = pad.id(),
                                               .onScreen = aim->onScreen,
                                               .x = aim->x,
                                               .y = aim->y});
                    }
                }
                continue;
            }
            if (pad.lent && reader_ == PadReader::Service) {
                if (hungUp) {
                    gone.push_back(source.index);
                }
                continue;
            }
            const bool fromExtension = source.kind == Polled::Kind::Extension;
            const bool fromPartner = source.kind == Polled::Kind::Partner;
            EvdevDevice& device = fromExtension ? *pad.extension
                                  : fromPartner ? *pad.partner
                                                : *pad.device;
            if (!device.read(read) || hungUp) {
                (fromExtension ? extensionGone
                 : fromPartner ? partnerGone
                               : gone)
                    .push_back(source.index);
                continue;
            }
            if (!fromExtension && pad.camera) {
                // A game reads the remote's A as its own, wherever the remote points.
                const bool shellHolds =
                    applied_.claim == Claim::Free || applied_.claim == Claim::Shell;
                std::erase_if(read, [&](const PadEvent& event) {
                    if (event.type != EV_KEY || event.code != BTN_A) {
                        return false;
                    }
                    const bool pointer = event.value == 1
                                             ? shellHolds && pad.pointer.press(true)
                                             : event.value == 0 && pad.pointer.press(false);
                    if (pointer) {
                        events.push_back(Event{.kind = Event::Kind::PointerButton,
                                               .pressed = event.value == 1,
                                               .device = pad.name(),
                                               .source = pad.id()});
                    }
                    return pointer;
                });
            }
            if (pad.joycon) {
                JoyConHold& held = fromPartner ? pad.joycon->partnerHeld : pad.joycon->held;
                for (const PadEvent& event : read) {
                    held.take(fromPartner ? otherHalf(pad.joycon->side) : pad.joycon->side, event);
                }
            }
            std::vector<PadEvent> forward;
            const std::size_t before = events.size();
            const WiiRemotePart part =
                fromExtension ? *pad.extension->wiiRemotePart() : WiiRemotePart::Remote;
            for (const PadEvent& event :
                 pad.joycon ? pad.fromJoyCon(read, fromPartner ? otherHalf(pad.joycon->side)
                                                               : pad.joycon->side)
                            : pad.translatable(read, part)) {
                pad.translator.translate(event, forward, events, now);
            }
            for (std::size_t i = before; i < events.size(); ++i) {
                events[i].source = pad.id();
            }
            const PadAxes stand = axesOf(pad);
            {
                const std::lock_guard lock{mutex_};
                axes_[pad.id()] = stand;
                pulls_[pad.id()].add(stand.raw);
            }
            if (pad.live) {
                write(pad, forward);
            }
        }
        for (const auto& pad : pads_) {
            if (const auto ends = pad->translator.tapEnds(); ends && *ends <= now) {
                std::vector<PadEvent> forward;
                pad->translator.endTap(forward);
                if (pad->live) {
                    write(*pad, forward);
                }
            }
        }
        for (const std::size_t i : extensionGone) {
            if (std::ranges::find(gone, i) == gone.end()) {
                lucent::info("gamepad", "extension unplugged from {}", pads_[i]->name());
                setExtension(*pads_[i], std::nullopt);
            }
        }
        for (const std::size_t i : partnerGone) {
            if (std::ranges::find(gone, i) == gone.end()) {
                setPartner(*pads_[i], std::nullopt);
            }
        }
        for (const std::size_t i : cameraGone) {
            Pad& pad = *pads_[i];
            pad.camera.reset();
            pad.pointer = WiiPointer{};
            pad.pointer.setRange(applied_.pointer);
            events.push_back(Event{.kind = Event::Kind::Pointer,
                                   .device = pad.name(),
                                   .source = pad.id(),
                                   .onScreen = false});
        }
        for (const std::size_t i : motionGone) {
            pads_[i]->motion.reset();
            const std::lock_guard lock{mutex_};
            motions_.erase(pads_[i]->id());
            turns_.erase(pads_[i]->id());
        }
        for (const std::size_t i : std::views::reverse(looseGone)) {
            loose_.erase(loose_.begin() + static_cast<std::ptrdiff_t>(i));
        }
        std::vector<std::filesystem::path> leftHalves;
        for (const std::size_t i : std::views::reverse(gone)) {
            if (pads_[i]->partner && std::ranges::find(partnerGone, i) == partnerGone.end()) {
                leftHalves.push_back(pads_[i]->partner->node());
            }
            drop(i, events);
        }
        for (const std::filesystem::path& half : leftHalves) {
            // The half left behind plays on alone.
            add(half);
        }
        changeJoyCons(events);
        for (const std::size_t i : std::views::reverse(slotsGone)) {
            const WiiSlot* slot = slots_[i].get();
            const auto pad = std::ranges::find(pads_, slot, &Pad::slot);
            if (pad != pads_.end()) {
                drop(static_cast<std::size_t>(pad - pads_.begin()), events);
            }
            lucent::info("gamepad", "DolphinBar slot {} is gone", slot->node().string());
            slots_.erase(slots_.begin() + static_cast<std::ptrdiff_t>(i));
        }
        if (!slots_.empty() && std::chrono::steady_clock::now() >= asked_ + askEvery) {
            askSlots(events);
        }
        handOver(fds[handover], fds[handover + 1], events);
        // A batch is forwarded before its controls are reported.
        publish(events);

        if ((static_cast<unsigned>(fds[1].revents) & unsigned{POLLIN}) != 0U) {
            std::array<char, 4096> buffer{};
            const ssize_t got = ::read(watch_, buffer.data(), buffer.size());
            bool hidrawChanged = false;
            for (ssize_t at = 0; at < got;) {
                const auto* change = reinterpret_cast<const inotify_event*>(buffer.data() + at);
                if (change->len > 0 && change->wd == hidWatch_) {
                    hidrawChanged =
                        hidrawChanged || std::string_view{change->name}.starts_with("hidraw");
                } else if (change->len > 0) {
                    add(inputDir_ / change->name);
                }
                at += static_cast<ssize_t>(sizeof(inotify_event) + change->len);
            }
            if (hidrawChanged) {
                openSlots();
            }
        }
    }
}

} // namespace opensu::gamepad
