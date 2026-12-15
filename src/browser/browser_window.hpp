// browser_window — the browser's one full-screen GTK window: a bar (Back, Forward, Reload, the
// address field, Close) over a WebKit view whose cookies and cache live in the profile, if any.
// With a watched prefix, the first address that starts with it is printed and ends the run. In
// picking mode, a picture's context menu has Use as cover and the bar Use this image (while the
// page is a picture); either prints the picture's address and ends the run. Spatial navigation is
// on, so the arrow keys move between links and pictures and the menu key opens a picture's menu.
#pragma once

#include <string>

#include <webkit2/webkit2.h>

#include "browser_options.hpp"

namespace opensu::browser {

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
    static gboolean onContextMenu(WebKitWebView* view, WebKitContextMenu* menu, GdkEvent* event,
                                  WebKitHitTestResult* hit, gpointer self);
    static void onLoad(WebKitWebView* view, WebKitLoadEvent event, gpointer self);
    static void onUseImage(GtkButton* button, gpointer self);
    static void onUseAsCover(GSimpleAction* action, GVariant* uri, gpointer self);

    /// Prints the picked picture's address and ends the run.
    void pick(const char* uri);

    void finish();

    std::string watch_;
    bool pickImage_{false};
    WebKitWebsiteDataManager* data_{nullptr};
    WebKitWebContext* context_{nullptr};
    GtkWidget* window_{nullptr};
    GtkWidget* address_{nullptr};
    /// Use this image, in picking mode.
    GtkWidget* useImage_{nullptr};
    GSimpleAction* useAsCover_{nullptr};
    WebKitWebView* view_{nullptr};
    GMainLoop* loop_{nullptr};
};

} // namespace opensu::browser
