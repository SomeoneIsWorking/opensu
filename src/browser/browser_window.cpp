#include "browser_window.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string_view>

#include "lucent/log.h"

namespace opensu::browser {

namespace {

WebKitWebsiteDataManager* dataManagerFor(const std::filesystem::path& profile) {
    if (profile.empty()) {
        return webkit_website_data_manager_new_ephemeral();
    }
    const std::string data = (profile / "data").string();
    const std::string cache = (profile / "cache").string();
    return WEBKIT_WEBSITE_DATA_MANAGER(
        g_object_new(WEBKIT_TYPE_WEBSITE_DATA_MANAGER, "base-data-directory", data.c_str(),
                     "base-cache-directory", cache.c_str(), nullptr));
}

/// How much larger than at 96 dpi the bar and the pages are drawn: a page fills the screen as it
/// fills an 800 pixel tall one, so it reads from a sofa and on a handheld alike.
double screenScale() {
    constexpr double pageHeight = 800.0;
    GdkMonitor* monitor = gdk_display_get_monitor(gdk_display_get_default(), 0);
    if (monitor == nullptr) {
        return 1.0;
    }
    GdkRectangle screen{};
    gdk_monitor_get_geometry(monitor, &screen);
    return std::max(screen.height / pageHeight, 1.0);
}

/// A menu's entries as tall as a finger needs, in the menu's own text size.
void spaceMenus() {
    GtkCssProvider* style = gtk_css_provider_new();
    gtk_css_provider_load_from_data(style, "menu menuitem { padding: 0.7em 1em; }", -1, nullptr);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(), GTK_STYLE_PROVIDER(style),
                                              GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    g_object_unref(style);
}

GtkWidget* iconButton(const char* icon, const char* name, GCallback clicked, gpointer self) {
    constexpr double iconSide = 24.0;
    GtkWidget* button = gtk_button_new_from_icon_name(icon, GTK_ICON_SIZE_LARGE_TOOLBAR);
    gtk_image_set_pixel_size(GTK_IMAGE(gtk_button_get_image(GTK_BUTTON(button))),
                             static_cast<int>(std::lround(iconSide * screenScale())));
    // No tooltip: the pointer rests on the bar when a page opens, and one would cover the button.
    atk_object_set_name(gtk_widget_get_accessible(button), name);
    g_signal_connect(button, "clicked", clicked, self);
    return button;
}

} // namespace

BrowserWindow::BrowserWindow(const Options& options)
    : watch_{options.watch}, watchText_{options.watchText}, pickImage_{options.pickImage},
      data_{dataManagerFor(options.profile)},
      context_{webkit_web_context_new_with_website_data_manager(data_)},
      loop_{g_main_loop_new(nullptr, FALSE)} {
    if (!options.profile.empty()) {
        const std::string cookies = (options.profile / "cookies.sqlite").string();
        webkit_cookie_manager_set_persistent_storage(
            webkit_website_data_manager_get_cookie_manager(data_), cookies.c_str(),
            WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);
    }
    // GTK draws text by the font dpi, and WebKit lays pages out by it.
    constexpr double fontDpi = 96.0 * 1024.0;
    g_object_set(gtk_settings_get_default(), "gtk-xft-dpi",
                 static_cast<int>(std::lround(fontDpi * screenScale())), nullptr);
    spaceMenus();
    view_ = WEBKIT_WEB_VIEW(webkit_web_view_new_with_context(context_));
    address_ = gtk_entry_new();
    gtk_widget_set_hexpand(address_, TRUE);
    g_signal_connect(address_, "activate", G_CALLBACK(onActivate), this);

    GtkWidget* bar = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 4);
    gtk_box_pack_start(GTK_BOX(bar), iconButton("go-previous", "Back", G_CALLBACK(onBack), this),
                       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), iconButton("go-next", "Forward", G_CALLBACK(onForward), this),
                       FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar),
                       iconButton("view-refresh", "Reload", G_CALLBACK(onReload), this), FALSE,
                       FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bar), address_, TRUE, TRUE, 0);
    if (pickImage_) {
        useImage_ = gtk_button_new_with_label("Use this image");
        gtk_widget_set_tooltip_text(useImage_, "Use the picture this page shows as the cover");
        gtk_widget_set_sensitive(useImage_, FALSE);
        g_signal_connect(useImage_, "clicked", G_CALLBACK(onUseImage), this);
        gtk_box_pack_start(GTK_BOX(bar), useImage_, FALSE, FALSE, 0);
        useAsCover_ = g_simple_action_new("use-as-cover", G_VARIANT_TYPE_STRING);
        g_signal_connect(useAsCover_, "activate", G_CALLBACK(onUseAsCover), this);
        g_signal_connect(view_, "load-changed", G_CALLBACK(onLoad), this);
        g_signal_connect(view_, "key-press-event", G_CALLBACK(onKey), this);
    }
    // A held finger would drag the link or picture away instead of opening its menu.
    WebKitUserStyleSheet* undraggable = webkit_user_style_sheet_new(
        "a, img { -webkit-user-drag: none; }", WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
        WEBKIT_USER_STYLE_LEVEL_USER, nullptr, nullptr);
    webkit_user_content_manager_add_style_sheet(webkit_web_view_get_user_content_manager(view_),
                                                undraggable);
    webkit_user_style_sheet_unref(undraggable);
    longPress_ = gtk_gesture_long_press_new(GTK_WIDGET(view_));
    gtk_event_controller_set_propagation_phase(GTK_EVENT_CONTROLLER(longPress_), GTK_PHASE_CAPTURE);
    g_signal_connect(longPress_, "pressed", G_CALLBACK(onLongPress), this);
    g_signal_connect(longPress_, "end", G_CALLBACK(onPressEnd), this);
    g_signal_connect(view_, "context-menu", G_CALLBACK(onContextMenu), this);
    g_signal_connect(view_, "create", G_CALLBACK(onNewWindow), this);
    gtk_box_pack_start(GTK_BOX(bar), iconButton("window-close", "Close", G_CALLBACK(onClose), this),
                       FALSE, FALSE, 0);

    GtkWidget* column = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_pack_start(GTK_BOX(column), bar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(column), GTK_WIDGET(view_), TRUE, TRUE, 0);

    window_ = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window_), OPENSU_DISPLAY_NAME " browser");
    gtk_window_set_default_size(GTK_WINDOW(window_), 1280, 800);
    gtk_container_add(GTK_CONTAINER(window_), column);
    g_signal_connect(window_, "delete-event", G_CALLBACK(onDelete), this);
    g_signal_connect(view_, "notify::uri", G_CALLBACK(onUri), this);
    if (watchText_) {
        g_signal_connect(view_, "load-changed", G_CALLBACK(onWatchedLoad), this);
    }

    webkit_web_view_load_uri(view_, addressOf(options.url).c_str());
    gtk_window_fullscreen(GTK_WINDOW(window_));
    gtk_widget_show_all(window_);
    gtk_widget_grab_focus(GTK_WIDGET(view_));
}

BrowserWindow::~BrowserWindow() {
    if (window_ != nullptr) {
        gtk_widget_destroy(window_);
    }
    if (useAsCover_ != nullptr) {
        g_object_unref(useAsCover_);
    }
    if (menuSource_ != 0) {
        g_source_remove(menuSource_);
    }
    if (longPress_ != nullptr) {
        g_object_unref(longPress_);
    }

    g_object_unref(context_);
    g_object_unref(data_);
    g_main_loop_unref(loop_);
}

void BrowserWindow::run() {
    g_main_loop_run(loop_);
}

void BrowserWindow::finish() {
    g_main_loop_quit(loop_);
}

bool BrowserWindow::watched(const gchar* uri) const {
    return uri != nullptr && !watch_.empty() && std::string_view{uri}.starts_with(watch_);
}

void BrowserWindow::give(std::string_view result) {
    const std::string line = resultLine(result);
    std::fwrite(line.data(), 1, line.size(), stdout);
    std::fflush(stdout);
    finish();
}

void BrowserWindow::pick(const char* uri) {
    lucent::info("browser", "picked a picture");
    give(uri);
}

void BrowserWindow::onUri(WebKitWebView* view, GParamSpec* /*spec*/, gpointer self) {
    auto* window = static_cast<BrowserWindow*>(self);
    const gchar* uri = webkit_web_view_get_uri(view);
    if (uri == nullptr) {
        return;
    }
    if (!gtk_widget_has_focus(window->address_)) {
        gtk_entry_set_text(GTK_ENTRY(window->address_), uri);
    }
    if (!window->watchText_ && window->watched(uri)) {
        lucent::info("browser", "reached the watched address");
        window->give(uri);
    }
}

void BrowserWindow::onWatchedLoad(WebKitWebView* view, WebKitLoadEvent event, gpointer self) {
    WebKitWebResource* page = webkit_web_view_get_main_resource(view);
    if (event != WEBKIT_LOAD_FINISHED || page == nullptr ||
        !static_cast<BrowserWindow*>(self)->watched(webkit_web_view_get_uri(view))) {
        return;
    }
    webkit_web_resource_get_data(page, nullptr, onWatchedText, self);
}

void BrowserWindow::onWatchedText(GObject* page, GAsyncResult* result, gpointer self) {
    gsize size = 0;
    GError* error = nullptr;
    guchar* text =
        webkit_web_resource_get_data_finish(WEBKIT_WEB_RESOURCE(page), result, &size, &error);
    if (text == nullptr) {
        lucent::warn("browser", "the watched page's text: {}",
                     error != nullptr ? error->message : "none");
        g_clear_error(&error);
        return;
    }
    lucent::info("browser", "read the watched page");
    const std::string read(text, text + size);
    g_free(text);
    static_cast<BrowserWindow*>(self)->give(read);
}

void BrowserWindow::onActivate(GtkEntry* entry, gpointer self) {
    auto* window = static_cast<BrowserWindow*>(self);
    webkit_web_view_load_uri(window->view_, addressOf(gtk_entry_get_text(entry)).c_str());
    gtk_widget_grab_focus(GTK_WIDGET(window->view_));
}

void BrowserWindow::onBack(GtkButton* /*button*/, gpointer self) {
    webkit_web_view_go_back(static_cast<BrowserWindow*>(self)->view_);
}

void BrowserWindow::onForward(GtkButton* /*button*/, gpointer self) {
    webkit_web_view_go_forward(static_cast<BrowserWindow*>(self)->view_);
}

void BrowserWindow::onReload(GtkButton* /*button*/, gpointer self) {
    webkit_web_view_reload(static_cast<BrowserWindow*>(self)->view_);
}

void BrowserWindow::onClose(GtkButton* /*button*/, gpointer self) {
    static_cast<BrowserWindow*>(self)->finish();
}

gboolean BrowserWindow::onDelete(GtkWidget* /*widget*/, GdkEvent* /*event*/, gpointer self) {
    static_cast<BrowserWindow*>(self)->finish();
    return TRUE;
}

gboolean BrowserWindow::onContextMenu(WebKitWebView* /*view*/, WebKitContextMenu* menu,
                                      GdkEvent* /*event*/, WebKitHitTestResult* hit,
                                      gpointer self) {
    // The stage shows one browser window, so these would do what Open does.
    for (GList* at = webkit_context_menu_get_items(menu); at != nullptr;) {
        auto* item = static_cast<WebKitContextMenuItem*>(at->data);
        at = at->next;
        const WebKitContextMenuAction action = webkit_context_menu_item_get_stock_action(item);
        if (action == WEBKIT_CONTEXT_MENU_ACTION_OPEN_LINK_IN_NEW_WINDOW ||
            action == WEBKIT_CONTEXT_MENU_ACTION_OPEN_FRAME_IN_NEW_WINDOW) {
            webkit_context_menu_remove(menu, item);
        }
    }
    auto* window = static_cast<BrowserWindow*>(self);
    if (!window->pickImage_ || webkit_hit_test_result_context_is_image(hit) == FALSE) {
        return FALSE;
    }
    const gchar* uri = webkit_hit_test_result_get_image_uri(hit);
    if (uri == nullptr || !pickable(uri)) {
        return FALSE;
    }
    webkit_context_menu_prepend(menu, webkit_context_menu_item_new_separator());
    webkit_context_menu_prepend(
        menu, webkit_context_menu_item_new_from_gaction(G_ACTION(window->useAsCover_),
                                                        "Use as cover", g_variant_new_string(uri)));
    return FALSE;
}

void BrowserWindow::onLoad(WebKitWebView* view, WebKitLoadEvent event, gpointer self) {
    if (event != WEBKIT_LOAD_FINISHED) {
        return;
    }
    auto* window = static_cast<BrowserWindow*>(self);
    WebKitWebResource* page = webkit_web_view_get_main_resource(view);
    WebKitURIResponse* response =
        page == nullptr ? nullptr : webkit_web_resource_get_response(page);
    const gchar* type = response == nullptr ? nullptr : webkit_uri_response_get_mime_type(response);
    const gchar* uri = webkit_web_view_get_uri(view);
    const bool picture = type != nullptr && std::string_view{type}.starts_with("image/") &&
                         uri != nullptr && pickable(uri);
    gtk_widget_set_sensitive(window->useImage_, picture ? TRUE : FALSE);
}

void BrowserWindow::onUseImage(GtkButton* /*button*/, gpointer self) {
    auto* window = static_cast<BrowserWindow*>(self);
    if (const gchar* uri = webkit_web_view_get_uri(window->view_); uri != nullptr) {
        window->pick(uri);
    }
}

void BrowserWindow::onLongPress(GtkGestureLongPress* /*gesture*/, gdouble x, gdouble y,
                                gpointer self) {
    auto* window = static_cast<BrowserWindow*>(self);
    window->held_ = true;
    window->pressedX_ = x;
    window->pressedY_ = y;
    // The lift's click is eaten in the page, so it does not also follow the link under the
    // finger; the next press disarms it.
    constexpr const char* eatClick =
        "(() => { const eat = (e) => { e.preventDefault(); e.stopImmediatePropagation(); }; "
        "addEventListener('click', eat, {capture: true, once: true}); "
        "addEventListener('mousedown', () => removeEventListener('click', eat, true), "
        "{capture: true, once: true}); })()";
    webkit_web_view_evaluate_javascript(window->view_, eatClick, -1, nullptr, nullptr, nullptr,
                                        nullptr, nullptr);
}

gboolean BrowserWindow::onKey(GtkWidget* /*view*/, GdkEventKey* event, gpointer self) {
    auto* window = static_cast<BrowserWindow*>(self);
    // Enter on a page that is a picture uses it, as Use this image does.
    const bool enter = event->keyval == GDK_KEY_Return || event->keyval == GDK_KEY_KP_Enter;
    if (!enter || gtk_widget_get_sensitive(window->useImage_) == FALSE) {
        return FALSE;
    }
    onUseImage(nullptr, self);
    return TRUE;
}

void BrowserWindow::onPressEnd(GtkGesture* /*gesture*/, GdkEventSequence* /*sequence*/,
                               gpointer self) {
    auto* window = static_cast<BrowserWindow*>(self);
    if (window->held_ && window->menuSource_ == 0) {
        // Once the view has had the lift, which would close the menu.
        window->menuSource_ = g_idle_add(onPressMenu, self);
    }
    window->held_ = false;
}

gboolean BrowserWindow::onPressMenu(gpointer self) {
    auto* window = static_cast<BrowserWindow*>(self);
    window->menuSource_ = 0;
    GtkWidget* view = GTK_WIDGET(window->view_);
    GdkWindow* inside = gtk_widget_get_window(view);
    int left = 0;
    int top = 0;
    gdk_window_get_origin(inside, &left, &top);
    for (const GdkEventType type : {GDK_BUTTON_PRESS, GDK_BUTTON_RELEASE}) {
        GdkEvent* click = gdk_event_new(type);
        click->button.window = GDK_WINDOW(g_object_ref(inside));
        click->button.time = GDK_CURRENT_TIME;
        click->button.button = GDK_BUTTON_SECONDARY;
        click->button.x = window->pressedX_;
        click->button.y = window->pressedY_;
        click->button.x_root = left + window->pressedX_;
        click->button.y_root = top + window->pressedY_;
        gdk_event_set_device(
            click, gdk_seat_get_pointer(gdk_display_get_default_seat(gdk_display_get_default())));
        gtk_widget_event(view, click);
        gdk_event_free(click);
    }
    return G_SOURCE_REMOVE;
}

GtkWidget* BrowserWindow::onNewWindow(WebKitWebView* view, WebKitNavigationAction* action,
                                      gpointer /*self*/) {
    // The stage shows one browser window.
    webkit_web_view_load_request(view, webkit_navigation_action_get_request(action));
    return nullptr;
}

void BrowserWindow::onUseAsCover(GSimpleAction* /*action*/, GVariant* uri, gpointer self) {
    static_cast<BrowserWindow*>(self)->pick(g_variant_get_string(uri, nullptr));
}

} // namespace opensu::browser
