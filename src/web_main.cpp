#include <gtk/gtk.h>
#include <webkit2/webkit2.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "game.hpp"
#include "web_bridge.hpp"

namespace {

namespace fs = std::filesystem;

struct AppCtx {
    fcm::WebBridge* bridge{};
    WebKitWebView* webView{};
    fs::path webRoot;
    fs::path assetsRoot;
};

fs::path findDir(const std::vector<fs::path>& candidates) {
    for (const auto& p : candidates) {
        std::error_code ec;
        if (fs::is_directory(p, ec)) return fs::canonical(p, ec);
    }
    return {};
}

const char* mimeFor(const fs::path& p) {
    const std::string ext = p.extension().string();
    if (ext == ".html") return "text/html; charset=utf-8";
    if (ext == ".js" || ext == ".mjs") return "application/javascript; charset=utf-8";
    if (ext == ".css") return "text/css; charset=utf-8";
    if (ext == ".json") return "application/json; charset=utf-8";
    if (ext == ".png") return "image/png";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".wav") return "audio/wav";
    if (ext == ".ttf") return "font/ttf";
    return "application/octet-stream";
}

void onUriScheme(WebKitURISchemeRequest* req, gpointer userData) {
    auto* ctx = static_cast<AppCtx*>(userData);
    const char* uri = webkit_uri_scheme_request_get_uri(req);
    std::string path = uri ? uri : "";
    fs::path base;
    if (path.rfind("fcm26://app/", 0) == 0) {
        path = path.substr(12);
        base = ctx->webRoot;
    } else if (path.rfind("fcm26://assets/", 0) == 0) {
        path = path.substr(15);
        base = ctx->assetsRoot;
    } else {
        GError* err = g_error_new_literal(G_FILE_ERROR, G_FILE_ERROR_NOENT, "Rota inválida");
        webkit_uri_scheme_request_finish_error(req, err);
        g_error_free(err);
        return;
    }
    const auto qpos = path.find('?');
    if (qpos != std::string::npos) path.resize(qpos);
    if (path.empty() || path == "/") path = "index.html";
    const fs::path full = (base / path).lexically_normal();
    std::ifstream file(full, std::ios::binary | std::ios::ate);
    if (!file) {
        GError* err = g_error_new_literal(G_FILE_ERROR, G_FILE_ERROR_NOENT, "Não encontrado");
        webkit_uri_scheme_request_finish_error(req, err);
        g_error_free(err);
        return;
    }
    const auto size = file.tellg();
    file.seekg(0);
    auto* buf = static_cast<char*>(g_malloc(static_cast<gsize>(size)));
    file.read(buf, size);
    GInputStream* stream = g_memory_input_stream_new_from_data(buf, size, g_free);
    webkit_uri_scheme_request_finish(req, stream, size, mimeFor(full));
    g_object_unref(stream);
}

void onScriptMessage(WebKitUserContentManager*, WebKitJavascriptResult* res, gpointer userData) {
    auto* ctx = static_cast<AppCtx*>(userData);
    JSCValue* val = webkit_javascript_result_get_js_value(res);
    if (!jsc_value_is_string(val)) return;
    gchar* raw = jsc_value_to_string(val);
    std::string msg = raw ? raw : "";
    g_free(raw);

    // Formato: "<id>\n<cmd>\n<payloadJson>"
    const size_t p1 = msg.find('\n');
    const size_t p2 = (p1 == std::string::npos) ? std::string::npos : msg.find('\n', p1 + 1);
    if (p1 == std::string::npos || p2 == std::string::npos) return;
    const std::string id = msg.substr(0, p1);
    const std::string cmd = msg.substr(p1 + 1, p2 - p1 - 1);
    const std::string payload = msg.substr(p2 + 1);

    const std::string reply = ctx->bridge->handle(cmd, payload);
    const std::string js = "window.__fcm26Resolve(" + id + "," + reply + ");";
    webkit_web_view_evaluate_javascript(ctx->webView, js.c_str(), -1, nullptr, nullptr, nullptr,
                                        nullptr, nullptr);
}

void onLoadFailed(WebKitWebView*, WebKitLoadEvent, gchar* uri, GError* err, gpointer) {
    std::fprintf(stderr, "[web] falha ao carregar %s: %s\n", uri ? uri : "", err ? err->message : "");
}

} // namespace

int main(int argc, char** argv) {
    fs::path dataDir = fcm::defaultDataDirectory();
    std::string headlessCmd;
    std::string headlessPayload = "{}";
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--headless-cmd" && i + 1 < argc) {
            headlessCmd = argv[++i];
            if (i + 1 < argc) headlessPayload = argv[++i];
        } else {
            dataDir = arg;
        }
    }

    fcm::Game game;
    game.load(dataDir);
    fcm::WebBridge bridge(game);

    if (!headlessCmd.empty()) {
        std::cout << bridge.handle(headlessCmd, headlessPayload) << "\n";
        return 0;
    }

    gtk_init(&argc, &argv);

    AppCtx ctx;
    ctx.bridge = &bridge;
    ctx.webRoot = findDir({"web/dist", "../web/dist", "web"});
    ctx.assetsRoot = findDir({"assets/extracted", "../assets/extracted"});

    WebKitWebContext* webCtx = webkit_web_context_get_default();
    webkit_web_context_register_uri_scheme(webCtx, "fcm26", onUriScheme, &ctx, nullptr);
    WebKitSecurityManager* sec = webkit_web_context_get_security_manager(webCtx);
    webkit_security_manager_register_uri_scheme_as_cors_enabled(sec, "fcm26");
    webkit_security_manager_register_uri_scheme_as_secure(sec, "fcm26");

    WebKitUserContentManager* ucm = webkit_user_content_manager_new();
    g_signal_connect(ucm, "script-message-received::fcm26", G_CALLBACK(onScriptMessage), &ctx);
    webkit_user_content_manager_register_script_message_handler(ucm, "fcm26");

    int winW = 1366, winH = 768;
    if (const char* w = std::getenv("FCM26_WINDOW_WIDTH")) winW = std::max(800, std::atoi(w));
    if (const char* h = std::getenv("FCM26_WINDOW_HEIGHT")) winH = std::max(600, std::atoi(h));

    GtkWidget* win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(win), "FCM26 Linux");
    gtk_window_set_default_size(GTK_WINDOW(win), winW, winH);
    gtk_window_set_position(GTK_WINDOW(win), GTK_WIN_POS_CENTER);
    g_signal_connect(win, "destroy", G_CALLBACK(gtk_main_quit), nullptr);

    GtkWidget* view = webkit_web_view_new_with_user_content_manager(ucm);
    ctx.webView = WEBKIT_WEB_VIEW(view);
    g_signal_connect(view, "load-failed", G_CALLBACK(onLoadFailed), nullptr);
    WebKitSettings* settings = webkit_web_view_get_settings(ctx.webView);
    webkit_settings_set_enable_webgl(settings, TRUE);
    webkit_settings_set_enable_accelerated_2d_canvas(settings, TRUE);
    GdkRGBA bg{0.063, 0.067, 0.078, 1.0};
    webkit_web_view_set_background_color(ctx.webView, &bg);
    gtk_container_add(GTK_CONTAINER(win), view);
    webkit_web_view_load_uri(ctx.webView, "fcm26://app/index.html");

    gtk_widget_show_all(win);
    gtk_main();
    return 0;
}
