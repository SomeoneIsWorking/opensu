#include "download_hold.hpp"

#include "activity_call.hpp"
#include "lucent/log.h"

namespace opensu::app {

void showDownloadNotice(const std::optional<DownloadNotice>& notice) {
    const android::ActivityCall call;
    if (!call.ready()) {
        return;
    }
    const jstring words = notice ? call.env()->NewStringUTF(notice->text.c_str()) : nullptr;
    call.env()->CallVoidMethod(call.activity(),
                               call.method("holdDownloads", "(Ljava/lang/String;I)V"), words,
                               static_cast<jint>(notice ? notice->permille.value_or(-1) : -1));
    if (words != nullptr) {
        call.env()->DeleteLocalRef(words);
    }
    if (const std::string thrown = call.takeException(); !thrown.empty()) {
        lucent::warn("downloads", "the notification failed: {}", thrown);
    }
}

} // namespace opensu::app
