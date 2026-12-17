#pragma once
#include <string_view>

namespace tv::view_only {
inline constexpr wchar_t kHostWindowTitle[] = L"TailRemote.ViewOnly";

constexpr bool allowsCaptureDesktop(bool viewOnly, bool attached, bool secure) {
    return !viewOnly || (attached && !secure);
}

// Viewers may negotiate and tune a media session, not manipulate the host.
// Keep the API allowlist shared by the tailnet and authenticated LAN listeners.
constexpr bool allowsApi(std::string_view method, std::string_view path, bool hostLocal) {
    if (!path.starts_with("/api/")) return true; // Viewer assets.
    const bool get = method == "GET" || method == "HEAD";
    if (get && (path == "/api/status" || path == "/api/device" || path == "/api/control-state"))
        return true;
    if (hostLocal && ((get && path == "/api/peers") || (method == "POST" && path == "/api/direct")))
        return true; // Owner's desktop panel still configures LAN access.
    if (method == "POST" && path == "/api/offer") return true;
    constexpr std::string_view prefix = "/api/sessions/";
    if (!path.starts_with(prefix)) return false;
    path.remove_prefix(prefix.size());
    const auto slash = path.find('/');
    if (path.empty() || slash == 0) return false;
    if (slash == std::string_view::npos) return method == "DELETE";
    const auto op = path.substr(slash);
    if (get) return op == "/stats";
    // Switching which existing display is streamed does not change its OS mode.
    return method == "POST" && (op == "/stream" || op == "/audio" || op == "/display");
}

constexpr bool allowsData(std::string_view payload) {
    // In-band keyframe recovery is a video operation, not remote input.
    return payload == "request-keyframe";
}

constexpr bool allowsConnectWake(bool test, bool viewOnly) {
    // The regular wake path also injects a mouse event.
    return !test && !viewOnly;
}
} // namespace tv::view_only
