#include "ViewOnly.h"
#include <string_view>

using tv::view_only::allowsApi;
using tv::view_only::allowsConnectWake;
using tv::view_only::allowsData;
using tv::view_only::allowsCaptureDesktop;

static_assert(allowsApi("GET", "/", false));
static_assert(allowsApi("GET", "/api/status", false));
static_assert(allowsApi("POST", "/api/offer", false));
static_assert(allowsApi("GET", "/api/sessions/session-id/stats", false));
static_assert(allowsApi("HEAD", "/api/sessions/session-id/stats", false));
static_assert(allowsApi("POST", "/api/sessions/session-id/audio", false));
static_assert(allowsApi("POST", "/api/sessions/session-id/stream", false));
static_assert(allowsApi("POST", "/api/sessions/session-id/display", false));
static_assert(allowsApi("DELETE", "/api/sessions/session-id", false));

static_assert(!allowsApi("GET", "/api/clipboard", false));
static_assert(!allowsApi("POST", "/api/clipboard", false));
static_assert(!allowsApi("POST", "/api/files/upload", false));
static_assert(!allowsApi("GET", "/api/files/download", false));
static_assert(!allowsApi("POST", "/api/drop-target", false));
static_assert(!allowsApi("GET", "/api/drop-target", false));
static_assert(!allowsApi("POST", "/api/displays", false));
static_assert(!allowsApi("DELETE", "/api/displays/virtual", false));
static_assert(!allowsApi("POST", "/api/displays/id/mode", false));
static_assert(!allowsApi("POST", "/api/wake", false));
static_assert(!allowsApi("POST", "/api/control-state", false));
static_assert(!allowsApi("POST", "/api/update/install", false));
static_assert(!allowsApi("POST", "/api/remote-unlock", false));
static_assert(!allowsApi("POST", "/api/direct", false));
static_assert(allowsApi("POST", "/api/direct", true));
static_assert(!allowsApi("POST", "/api/settings", true));
static_assert(!allowsApi("POST", "/api/sessions/id/input", false));
static_assert(!allowsApi("POST", "/api/sessions/id/nested/stream", false));
static_assert(!allowsApi("POST", "/api/sessions//stream", false));
static_assert(!allowsApi("POST", "/api/sessions/id/stream/", false));

static_assert(allowsData("request-keyframe"));
static_assert(!allowsData(std::string_view("request-keyframe\0", 17)));
static_assert(!allowsData(R"({"type":"key","action":"down","code":"KeyA"})"));
static_assert(!allowsData(R"({"type":"sas"})"));
static_assert(!allowsData(R"({"type":"gamepad"})"));
static_assert(!allowsData(std::string_view("\x01", 1)));
static_assert(!allowsConnectWake(false, true));  // No SendInput nudge when a viewer connects.
static_assert(allowsConnectWake(false, false));  // Existing Control behavior stays unchanged.
static_assert(!allowsConnectWake(true, false));  // HTTP fixture never wakes the test runner.

static_assert(allowsCaptureDesktop(true, true, false));
static_assert(!allowsCaptureDesktop(true, false, false));
static_assert(!allowsCaptureDesktop(true, true, true));
static_assert(allowsCaptureDesktop(false, true, true)); // Retain Control behavior.

int main() {}
