#include "CliInternal.h"
#include "Service.h"
#include "Tailnet.h"
#include "WinFs.h"
#include "ViewOnly.h"
#include <windows.h>
#include <shellapi.h>
#include <cstdio>

namespace tv::cli {
namespace {

bool launchAppDetached(const wchar_t* arg, HANDLE* process = nullptr) {
    auto dir = executableDirectory();
    auto exe = fs::join(dir, L"TailRemote.exe");
    if (!fs::exists(exe)) return false;
    std::wstring cmd = L"\"" + exe + L"\"";
    if (arg && *arg) {
        cmd += L" ";
        cmd += arg;
    }
    STARTUPINFOW si{sizeof(si)};
    PROCESS_INFORMATION pi{};
    DWORD flags = DETACHED_PROCESS | CREATE_NO_WINDOW | CREATE_NEW_PROCESS_GROUP;
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE,
                        flags | CREATE_BREAKAWAY_FROM_JOB, nullptr, dir.c_str(), &si, &pi) &&
        !CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE,
                        flags, nullptr, dir.c_str(), &si, &pi)) {
        return false;
    }
    CloseHandle(pi.hThread);
    if (process) *process = pi.hProcess;
    else CloseHandle(pi.hProcess);
    return true;
}

bool launchTrayDetached() {
    return launchAppDetached(L"--tray");
}

void ensureTrayRunning() {
    if (FindWindowW(L"TailRemoteHost", nullptr)) return;
    if (HANDLE m = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\TailRemote.Tray")) {
        CloseHandle(m);
        return;
    }
    launchTrayDetached();
}

bool stopWindowsServiceIfRunning(bool& attempted, std::string& errOut) {
    SC_HANDLE scm = OpenSCManagerW(nullptr, nullptr, SC_MANAGER_CONNECT);
    if (!scm) return false;
    SC_HANDLE svc = OpenServiceW(scm, L"TailRemote", SERVICE_QUERY_STATUS | SERVICE_STOP);
    bool canStop = (svc != nullptr);
    if (!svc) svc = OpenServiceW(scm, L"TailRemote", SERVICE_QUERY_STATUS);
    if (!svc) {
        CloseServiceHandle(scm);
        return false;
    }
    SERVICE_STATUS_PROCESS ssp{};
    DWORD needed = 0;
    bool running = QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, reinterpret_cast<LPBYTE>(&ssp),
                                        sizeof(ssp), &needed) &&
                   ssp.dwCurrentState != SERVICE_STOPPED;
    if (!running) {
        CloseServiceHandle(svc);
        CloseServiceHandle(scm);
        return false;
    }
    attempted = true;
    bool stopRequested = false;
    if (canStop) {
        SERVICE_STATUS st{};
        stopRequested = ControlService(svc, SERVICE_CONTROL_STOP, &st) != FALSE;
    }
    if (!stopRequested) {
        wchar_t sysDir[MAX_PATH]{};
        GetSystemDirectoryW(sysDir, ARRAYSIZE(sysDir));
        auto scExe = fs::join(sysDir, L"sc.exe");
        SHELLEXECUTEINFOW sei{sizeof(sei)};
        sei.fMask = SEE_MASK_NOCLOSEPROCESS;
        sei.lpVerb = L"runas";
        sei.lpFile = scExe.c_str();
        sei.lpParameters = L"stop TailRemote";
        sei.nShow = SW_HIDE;
        if (ShellExecuteExW(&sei)) {
            if (sei.hProcess) {
                WaitForSingleObject(sei.hProcess, 8000);
                CloseHandle(sei.hProcess);
            }
            stopRequested = true;
        } else {
            errOut = "TailRemote is running as a Windows service. Run from an elevated terminal or approve UAC to stop it.";
        }
    }
    bool stopped = false;
    if (stopRequested) {
        for (int i = 0; i < 40; ++i) {
            if (QueryServiceStatusEx(svc, SC_STATUS_PROCESS_INFO, reinterpret_cast<LPBYTE>(&ssp),
                                     sizeof(ssp), &needed) &&
                ssp.dwCurrentState == SERVICE_STOPPED) {
                stopped = true;
                break;
            }
            Sleep(200);
        }
        if (!stopped && errOut.empty())
            errOut = "Timed out waiting for TailRemote Windows service to stop.";
    }
    CloseServiceHandle(svc);
    CloseServiceHandle(scm);
    return stopped;
}

} // namespace

int runStart() {
    if (auto status = fetchStatus(); status && !status->root().str("url").empty()) {
        ensureTrayRunning();
        return emitStatus(*status, false);
    }

    auto exe = fs::join(executableDirectory(), L"TailRemote.exe");
    if (!fs::exists(exe)) {
        return fail("Could not locate TailRemote.exe");
    }
    if (serviceManaged()) {
        auto sr = ensureServiceRunning(true);
        if (sr.status == ServiceStartStatus::Cancelled || sr.status == ServiceStartStatus::Failed) {
            return fail(sr.error.empty() ? "Could not start the TailRemote service." : sr.error);
        }
    }
    if (!launchTrayDetached()) {
        return fail("Could not launch TailRemote.exe");
    }

    std::optional<JsonDoc> lastStatus;
    for (int i = 0; i < 60; ++i) {
        if (auto status = fetchStatus()) {
            const bool done = !status->root().str("url").empty() || !status->root().str("networkError").empty();
            lastStatus = std::move(status);
            if (done) return emitStatus(*lastStatus, false);
        }
        Sleep(250);
    }
    if (lastStatus) return emitStatus(*lastStatus, false);
    return fail("Timed out waiting for TailRemote host on 127.0.0.1:17581.");
}

int runStartViewOnly() {
    if (auto status = fetchStatus()) {
        if (!status->root().boolean("viewOnly", false)) {
            return fail("TailRemote Control is already running. Quit it before starting View only.");
        }
        return emitStatus(*status, false);
    }
    HANDLE launched = nullptr;
    if (!launchAppDetached(L"--view-only --headless", &launched)) {
        return fail("Could not launch TailRemote View only from this folder.");
    }
    struct CloseProcess { HANDLE h; ~CloseProcess() { CloseHandle(h); } } close{launched};
    std::optional<JsonDoc> lastStatus;
    const ULONGLONG deadline = GetTickCount64() + 15000;
    while (GetTickCount64() < deadline) {
        if (WaitForSingleObject(launched, 0) == WAIT_OBJECT_0) {
            return fail("View-only host exited. Confirm the signed-in Windows session, and that no other TailRemote host or service is running.");
        }
        if (auto status = fetchStatus()) {
            const auto row = status->root();
            if (!row.boolean("viewOnly", false)) {
                return fail("Existing TailRemote host is in Control mode; no View-only host was selected.");
            }
            const auto direct = row["direct"];
            const bool ready = !row.str("url").empty() || (direct.boolean("enabled", false) && direct.str("error").empty())
                || !row.str("networkError").empty();
            lastStatus = std::move(status);
            if (ready) return emitStatus(*lastStatus, false);
        }
        Sleep(250);
    }
    if (lastStatus) return emitStatus(*lastStatus, false);
    return fail("Timed out waiting for View-only status. Check `tailremote status`; do not switch to Control to retry.");
}

int runStopViewOnly() {
    const HWND wnd = FindWindowW(L"TailRemoteHost", view_only::kHostWindowTitle);
    if (!wnd) {
        std::fputs("No View-only host is running. Control and any service were left alone.\n", stdout);
        return 0;
    }
    DWORD pid = 0;
    GetWindowThreadProcessId(wnd, &pid);
    HANDLE proc = pid ? OpenProcess(SYNCHRONIZE, FALSE, pid) : nullptr;
    const bool posted = PostMessageW(wnd, WM_CLOSE, 0, 0) != FALSE;
    bool stopped = false;
    if (proc) {
        stopped = WaitForSingleObject(proc, 6000) == WAIT_OBJECT_0;
        CloseHandle(proc);
    } else {
        for (int i = 0; posted && i < 60 && IsWindow(wnd); ++i) Sleep(100);
        stopped = !IsWindow(wnd);
    }
    if (!stopped) return fail("View-only shutdown was not confirmed.");
    std::fputs("Stopped TailRemote View only.\n", stdout);
    return 0;
}

int runStop() {
    int stopped = 0;
    bool serviceAttempted = false;
    std::string serviceErr;
    if (stopWindowsServiceIfRunning(serviceAttempted, serviceErr)) {
        stopped = 1;
    } else if (serviceAttempted && !serviceErr.empty()) {
        return fail(serviceErr);
    }
    if (HWND wnd = FindWindowW(L"TailRemoteHost", nullptr)) {
        DWORD pid = 0;
        GetWindowThreadProcessId(wnd, &pid);
        HANDLE proc = pid ? OpenProcess(SYNCHRONIZE, FALSE, pid) : nullptr;
        PostMessageW(wnd, WM_CLOSE, 0, 0);
        if (proc) {
            WaitForSingleObject(proc, 4000);
            CloseHandle(proc);
        } else {
            for (int i = 0; i < 40 && IsWindow(wnd); ++i) Sleep(100);
        }
        stopped = 1;
    }
    std::fputs(stopped > 0 ? "Stopped TailRemote.\n" : "TailRemote is not running.\n", stdout);
    std::fflush(stdout);
    return 0;
}

} // namespace tv::cli
