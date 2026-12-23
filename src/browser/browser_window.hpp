// browser_window — the browser's one full-screen GTK window: a bar (Back, Forward, Reload, the
// address field, Close) over a WebKit view, both sized to the screen. Its cookies and cache live
// in the profile, if any. With a watched prefix, the first address that starts with it is
// printed and ends the run, or that page's text once it has loaded. A right click or a finger's
// long press opens the page's menu, and a link meant for a new window opens in this one. In picking
// mode, a picture's menu has Use as cover and the bar Use this image (while the page is a picture);
// either prints the picture's address and ends the run, as Enter does on a page that is a picture.
#pragma once

#include <string>
#include <string_view>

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
    static void onWatchedLoad(WebKitWebView* view, WebKitLoadEvent event, gpointer self);
    static void onWatchedText(GObject* page, GAsyncResult* result, gpointer self);
    static void onUseImage(GtkButton* button, gpointer self);
    static void onUseAsCover(GSimpleAction* action, GVariant* uri, gpointer self);
    static void onLongPress(GtkGestureLongPress* gesture, gdouble x, gdouble y, gpointer self);
    static gboolean onKey(GtkWidget* view, GdkEventKey* event, gpointer self);
    static void onPressEnd(GtkGesture* gesture, GdkEventSequence* sequence, gpointer self);
    /// Right-clicks the view where the long press was, which opens the page's menu there.
    static gboolean onPressMenu(gpointer self);
    static GtkWidget* onNewWindow(WebKitWebView* view, WebKitNavigationAction* action,
                                  gpointer self);

    /// Whether `uri` is the watched one.
    [[nodiscard]] bool watched(const gchar* uri) const;
    /// Prints `result` and ends the run.
    void give(std::string_view result);
    /// Prints the picked picture's address and ends the run.
    void pick(const char* uri);

    void finish();

    std::string watch_;
    bool watchText_{false};
    bool pickImage_{false};
    WebKitWebsiteDataManager* data_{nullptr};
    WebKitWebContext* context_{nullptr};
    GtkWidget* window_{nullptr};
    GtkWidget* address_{nullptr};
    /// Use this image, in picking mode.
    GtkWidget* useImage_{nullptr};
    GSimpleAction* useAsCover_{nullptr};
    /// Where the last long press was, in the view.
    double pressedX_{0};
    double pressedY_{0};
    /// A long press is held: its menu waits for the finger to lift.
    bool held_{false};
    GtkGesture* longPress_{nullptr};
    guint menuSource_{0};
    WebKitWebView* view_{nullptr};
    GMainLoop* loop_{nullptr};
};

} // namespace opensu::browser
