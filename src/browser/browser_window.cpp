#include "browser_window.hpp"

#include <cstdio>

#include "lucent/log.h"

namespace paintedwall::browser {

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

GtkWidget* iconButton(const char* icon, const char* tip, GCallback clicked, gpointer self) {
    GtkWidget* button = gtk_button_new_from_icon_name(icon, GTK_ICON_SIZE_LARGE_TOOLBAR);
    gtk_widget_set_tooltip_text(button, tip);
    g_signal_connect(button, "clicked", clicked, self);
    return button;
}

} // namespace

BrowserWindow::BrowserWindow(const Options& options)
    : watch_{options.watch}, data_{dataManagerFor(options.profile)},
      context_{webkit_web_context_new_with_website_data_manager(data_)},
      loop_{g_main_loop_new(nullptr, FALSE)} {
    if (!options.profile.empty()) {
        const std::string cookies = (options.profile / "cookies.sqlite").string();
        webkit_cookie_manager_set_persistent_storage(
            webkit_website_data_manager_get_cookie_manager(data_), cookies.c_str(),
            WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);
    }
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
    gtk_box_pack_start(GTK_BOX(bar), iconButton("window-close", "Close", G_CALLBACK(onClose), this),
                       FALSE, FALSE, 0);

    GtkWidget* column = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_box_pack_start(GTK_BOX(column), bar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(column), GTK_WIDGET(view_), TRUE, TRUE, 0);

    window_ = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(window_), "Painted Wall browser");
    gtk_window_set_default_size(GTK_WINDOW(window_), 1280, 800);
    gtk_container_add(GTK_CONTAINER(window_), column);
    g_signal_connect(window_, "delete-event", G_CALLBACK(onDelete), this);
    g_signal_connect(view_, "notify::uri", G_CALLBACK(onUri), this);

    webkit_web_view_load_uri(view_, addressOf(options.url).c_str());
    gtk_window_fullscreen(GTK_WINDOW(window_));
    gtk_widget_show_all(window_);
    gtk_widget_grab_focus(GTK_WIDGET(view_));
}

BrowserWindow::~BrowserWindow() {
    if (window_ != nullptr) {
        gtk_widget_destroy(window_);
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

void BrowserWindow::onUri(WebKitWebView* view, GParamSpec* /*spec*/, gpointer self) {
    auto* window = static_cast<BrowserWindow*>(self);
    const gchar* uri = webkit_web_view_get_uri(view);
    if (uri == nullptr) {
        return;
    }
    if (!gtk_widget_has_focus(window->address_)) {
        gtk_entry_set_text(GTK_ENTRY(window->address_), uri);
    }
    if (!window->watch_.empty() && std::string_view{uri}.starts_with(window->watch_)) {
        std::printf("%s\n", uri);
        std::fflush(stdout);
        lucent::info("browser", "reached the watched address");
        window->finish();
    }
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

} // namespace paintedwall::browser
