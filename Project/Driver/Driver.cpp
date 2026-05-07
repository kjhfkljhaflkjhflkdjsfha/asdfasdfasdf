// Driver/Driver.cpp
#include "Driver.hpp"
#include <tlhelp32.h>
#include <psapi.h>
#include <chrono>
#include <thread>
#include <filesystem>
#include "../Core/PageTableWalker.h"

// Global driver instance
CPUZDriver g_cpuDriver;

// Global PageTableWalker instance
PageTableWalker g_pageWalker;

// Kernel namespace global variables
DWORD Kernel::pid = 0;
DWORD64 Kernel::g_process_base = 0;

bool Kernel::checkload() {
    std::cout << "[*] Initializing CPU-Z driver..." << std::endl;
    bool result = g_cpuDriver.Initialize();

    if (result) {
        std::cout << "[+] CPU-Z driver initialized successfully!" << std::endl;

        // Test the driver with a known physical address
        char testBuf[64] = { 0 };
        if (g_cpuDriver.ReadPhysicalMemoryRaw(0x1000, testBuf, 16)) {
            std::cout << "[+] Driver test PASSED - Physical memory read working" << std::endl;
            std::cout << "[+] Sample data at physical address 0x1000: ";
            for (int i = 0; i < 16; i++) {
                printf("%02X ", (unsigned char)testBuf[i]);
            }
            std::cout << std::endl;
        }
        else {
            std::cout << "[!] Driver test FAILED - Physical memory read not working" << std::endl;
            std::cout << "[!] This may happen if driver is blocked by security software" << std::endl;
        }
    }
    else {
        std::cout << "[!] Failed to initialize CPU-Z driver" << std::endl;
        std::cout << "[!] Make sure CPU-Z is running as Administrator" << std::endl;
        std::cout << "[!] If CPU-Z is running, try closing and reopening it" << std::endl;
    }

    return result;
}

void Kernel::autth(int nothing) {
    std::cout << "[*] CPU-Z driver ready (Auth code: " << nothing << ")" << std::endl;

    // Initialize PageTableWalker after driver is ready
    if (g_pageWalker.IsInitialized()) {
        std::cout << "[+] PageTableWalker initialized successfully" << std::endl;
    }
    else {
        std::cout << "[!] PageTableWalker initialization failed - virtual translation may not work" << std::endl;
    }
}

DWORD Kernel::getpid(const wchar_t* processName) {
    DWORD processId = 0;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);

    if (snapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe;
        pe.dwSize = sizeof(PROCESSENTRY32W);

        if (Process32FirstW(snapshot, &pe)) {
            do {
                if (_wcsicmp(pe.szExeFile, processName) == 0) {
                    processId = pe.th32ProcessID;
                    break;
                }
            } while (Process32NextW(snapshot, &pe));
        }
        CloseHandle(snapshot);
    }
    return processId;
}

DWORD64 Kernel::getbase() {
    DWORD64 baseAddress = 0;

    // Try multiple methods to get base address
    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid);
    if (hProcess) {
        HMODULE hModules[1024];
        DWORD cbNeeded;

        if (EnumProcessModules(hProcess, hModules, sizeof(hModules), &cbNeeded)) {
            for (unsigned int i = 0; i < (cbNeeded / sizeof(HMODULE)); i++) {
                char szModName[MAX_PATH];
                if (GetModuleBaseNameA(hProcess, hModules[i], szModName, sizeof(szModName))) {
                    if (_stricmp(szModName, "PioneerGame.exe") == 0) {
                        MODULEINFO modInfo;
                        if (GetModuleInformation(hProcess, hModules[i], &modInfo, sizeof(modInfo))) {
                            baseAddress = (DWORD64)modInfo.lpBaseOfDll;
                            std::cout << "[*] Base address found: 0x" << std::hex << baseAddress << std::dec << std::endl;
                            break;
                        }
                    }
                }
            }
        }
        CloseHandle(hProcess);
    }

    if (!baseAddress) {
        std::cout << "[!] Could not get base address!" << std::endl;
    }

    return baseAddress;
}

// Virtual to Physical translation using PageTableWalker
DWORD64 Kernel::VirtualToPhysical(DWORD64 virtualAddress) {
    static uint64_t cachedCr3 = 0;
    static bool cr3Cached = false;

    // If this looks like a physical address, return it directly
    if (virtualAddress < 0xFFFFFFFF) {
        return virtualAddress;
    }

    // Get CR3 for the target process if not cached
    if (!cr3Cached && pid != 0) {
        g_pageWalker.SetProcessId(pid);
        cachedCr3 = g_pageWalker.GetProcessCr3();
        if (cachedCr3 != 0) {
            cr3Cached = true;
            std::cout << "[+] CR3 cached for translation" << std::endl;
        }
    }

    // Try to translate using CR3
    if (cr3Cached && cachedCr3 != 0) {
        uint64_t physicalAddr = g_pageWalker.VirtualToPhysical(cachedCr3, virtualAddress);
        if (physicalAddr != 0) {
            return physicalAddr;
        }
    }

    // Translation failed
    static bool warningShown = false;
    if (!warningShown && virtualAddress > 0xFFFFFFFF) {
        std::cout << "\n[!] ==========================================" << std::endl;
        std::cout << "[!] VirtualToPhysical translation failed for: 0x" << std::hex << virtualAddress << std::dec << std::endl;
        std::cout << "[!] ==========================================" << std::endl;
        std::cout << "[!] Make sure the vulnerable driver is properly loaded" << std::endl;
        std::cout << "[!] and that you stopped the protected cpuz162 service." << std::endl;
        std::cout << "[!] ==========================================\n" << std::endl;
        warningShown = true;
    }

    return 0;
}