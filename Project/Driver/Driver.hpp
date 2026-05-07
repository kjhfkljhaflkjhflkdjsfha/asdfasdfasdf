// Driver/Driver.hpp
#pragma once
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <iostream>
#include "CPUZDriver.h"

// Forward declare PageTableWalker
class PageTableWalker;
extern PageTableWalker g_pageWalker;

// Global driver instance
extern CPUZDriver g_cpuDriver;

namespace Kernel {
    extern DWORD pid;
    extern DWORD64 g_process_base;

    // Function declarations
    bool checkload();
    void autth(int nothing);
    DWORD getpid(const wchar_t* processName);
    DWORD64 getbase();
    DWORD64 VirtualToPhysical(DWORD64 virtualAddress);

    // Inline functions (safe in headers)
    inline void wmem(PVOID address, PVOID buffer, DWORD64 size) {
        std::cout << "[!] Write not supported by CPU-Z driver" << std::endl;
    }

    inline void simmousemov1(long x, long y) {
        SetCursorPos(x, y);
    }
}