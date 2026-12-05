// browser_window — the browser's one full-screen GTK window: a bar (Back, Forward, Reload, the
// address field, Close) over a WebKit view whose cookies and cache live in the profile, if any.
// With a watched prefix, the first address that starts with it is printed and ends the run.
#pragma once

#include <string>

#include <webkit2/webkit2.h>

#include "browser_options.hpp"

namespace paintedwall::browser {

class BrowserWindow {
  public:
    explicit BrowserWindow(const Options& options);
    ~BrowserWindow();

    BrowserWindow(const BrowserWindow&) = delete;
    BrowserWindow& operator=(const BrowserWindow&) = delete;

    /// Runs until the window closes or the watched address is reached.
    void run();

  private:
    static void onUri(WebKitWebView* view, GParamSpec* spec, gpointer self);
    static void onActivate(GtkEntry* entry, gpointer self);
    static void onBack(GtkButton* button, gpointer self);
    static void onForward(GtkButton* button, gpointer self);
    static void onReload(GtkButton* button, gpointer self);
    static void onClose(GtkButton* button, gpointer self);
    static gboolean onDelete(GtkWidget* widget, GdkEvent* event, gpointer self);

    void finish();

    std::string watch_;
    WebKitWebsiteDataManager* data_{nullptr};
    WebKitWebContext* context_{nullptr};
    GtkWidget* window_{nullptr};
    GtkWidget* address_{nullptr};
    WebKitWebView* view_{nullptr};
    GMainLoop* loop_{nullptr};
};

} // namespace paintedwall::browser
