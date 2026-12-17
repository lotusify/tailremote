#include "Host.h"
#include <windows.h>
#include <roapi.h>
#include <iostream>
#include <thread>
#include <string_view>
int wmain(int argc, wchar_t** argv) {
    if (argc != 3 && (argc != 4 || std::wstring_view(argv[3]) != L"--view-only")) return 2;
    const bool viewOnly = argc == 4;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    RoInitialize(RO_INIT_MULTITHREADED);
    std::atomic_bool quitting = false;
    tv::HostTestOptions options;
    options.webDirOverride = argv[1];
    options.transferDirectory = argv[2];
    options.listening = [](int port) { std::cout << port << std::endl; };
    std::thread input([&] { std::string line; std::getline(std::cin, line); quitting = true; });
    std::string err;
    if (!tv::serve(true, quitting, nullptr, nullptr, &options, &err, viewOnly)) {
        std::cerr << err << std::endl;
        std::exit(1);
    }
    input.join();
    RoUninitialize();
}
