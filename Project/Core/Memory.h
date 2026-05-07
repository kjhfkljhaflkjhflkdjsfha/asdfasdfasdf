#pragma once

#include "../Driver/Driver.hpp"
#include <vector>

// [REQUIRED FOR WINDOWS API PROCESS ENUMERATION]
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <tchar.h>
#include <cstdint>
#include <string>
#include <iostream>
#include <basetsd.h>
#include <iomanip>

// Debug statistics structure
struct MemoryDebugStats {
    uint64_t totalReads = 0;
    uint64_t successfulReads = 0;
    uint64_t failedReads = 0;
    uint64_t translationSuccesses = 0;
    uint64_t translationFailures = 0;
    uint64_t lastVirtualAddress = 0;
    uint64_t lastPhysicalAddress = 0;
    uint32_t lastReadSize = 0;
    bool lastReadSuccess = false;
    std::string lastError = "";

    void Reset() {
        totalReads = 0;
        successfulReads = 0;
        failedReads = 0;
        translationSuccesses = 0;
        translationFailures = 0;
    }

    float GetSuccessRate() {
        if (totalReads == 0) return 0.0f;
        return (float)successfulReads / (float)totalReads * 100.0f;
    }

    float GetTranslationRate() {
        uint64_t totalTranslations = translationSuccesses + translationFailures;
        if (totalTranslations == 0) return 0.0f;
        return (float)translationSuccesses / (float)totalTranslations * 100.0f;
    }

    void PrintToConsole() {
        std::cout << "\n=== MEMORY DEBUG STATS ===" << std::endl;
        std::cout << "Total Reads: " << totalReads << std::endl;
        std::cout << "Successful: " << successfulReads << std::endl;
        std::cout << "Failed: " << failedReads << std::endl;
        std::cout << "Success Rate: " << GetSuccessRate() << "%" << std::endl;
        std::cout << "Translations: " << translationSuccesses << " OK / " << translationFailures << " FAIL" << std::endl;
        std::cout << "Translation Rate: " << GetTranslationRate() << "%" << std::endl;
        if (lastVirtualAddress != 0) {
            std::cout << "Last VA: 0x" << std::hex << lastVirtualAddress << std::dec << std::endl;
            std::cout << "Last PA: 0x" << std::hex << lastPhysicalAddress << std::dec << std::endl;
        }
        std::cout << "==========================" << std::endl;
    }
};

class Memory
{
public:
    enum LoadError { noProcessID, noBaseAddress, success };
    enum MemoryStatus { bad, initialized, loaded };

protected:
    inline static uint64_t baseAddress = 0;
    inline static int processID = 0;
    inline static int client_base = 0;

private:
    inline static MemoryStatus status = bad;
    inline static int totalReads = 0;
    inline static int totalWrites = 0;
    inline static MemoryDebugStats debugStats;

public:
    Memory() = default;
    Memory::LoadError load(std::string processName);
    static void checkStatus();
    static MemoryStatus getStatus();
    static int getProcessID();
    static int getTotalReads();
    static int getTotalWrites();

    static uint64_t getBaseAddress() { return baseAddress; }
    static uint64_t getClientBase() { return client_base; }

    // Get debug statistics
    static MemoryDebugStats& GetDebugStats() { return debugStats; }

    // Print debug stats to console
    static void PrintDebugStats() { debugStats.PrintToConsole(); }

    static bool hookMouse(long x, long y, unsigned short button_flags) {
        Kernel::simmousemov1(x, y);
        return true;
    }

    // Test function to verify physical memory read
    static bool TestPhysicalRead() {
        std::cout << "\n[*] ========== MEMORY DEBUG TEST ==========" << std::endl;

        // Test 1: Read known physical address (0x1000 - ACPI/BIOS data)
        char testBuffer1[64] = { 0 };
        if (CPUZ::readPhysicalMemoryRaw(0x1000, testBuffer1, 16)) {
            std::cout << "[✓] TEST 1 PASSED: Physical memory read at 0x1000" << std::endl;
            std::cout << "    Data: ";
            for (int i = 0; i < 16; i++) {
                printf("%02X ", (unsigned char)testBuffer1[i]);
            }
            std::cout << std::endl;
        }
        else {
            std::cout << "[✗] TEST 1 FAILED: Cannot read physical memory at 0x1000" << std::endl;
            std::cout << "    Make sure CPU-Z is running as Administrator" << std::endl;
            return false;
        }

        // Test 2: Test virtual to physical translation with a known address
        if (baseAddress != 0) {
            std::cout << "\n[*] TEST 2: Testing virtual to physical translation" << std::endl;
            std::cout << "    Base Address: 0x" << std::hex << baseAddress << std::dec << std::endl;

            uint64_t testVirtual = baseAddress;
            uint64_t testPhysical = Kernel::VirtualToPhysical(testVirtual);

            if (testPhysical != 0 && testPhysical != testVirtual) {
                std::cout << "[✓] TEST 2 PASSED: VirtualToPhysical translation working" << std::endl;
                std::cout << "    Virtual: 0x" << std::hex << testVirtual << std::dec << std::endl;
                std::cout << "    Physical: 0x" << std::hex << testPhysical << std::dec << std::endl;
            }
            else if (testPhysical == testVirtual && testPhysical != 0) {
                std::cout << "[⚠] TEST 2 WARNING: Translation returned same address (no translation)" << std::endl;
            }
            else {
                std::cout << "[✗] TEST 2 FAILED: Translation returned 0" << std::endl;
            }
        }
        else {
            std::cout << "\n[*] TEST 2 SKIPPED: No base address available" << std::endl;
        }

        // Test 3: Try to read game memory using translation
        if (baseAddress != 0) {
            std::cout << "\n[*] TEST 3: Testing game memory read" << std::endl;
            uint32_t testDword = read<uint32_t>(baseAddress);
            if (testDword != 0 && testDword != 0xFFFFFFFF) {
                std::cout << "[✓] TEST 3 PASSED: Successfully read game memory!" << std::endl;
                std::cout << "    Value at base address: 0x" << std::hex << testDword << std::dec << std::endl;
            }
            else {
                std::cout << "[✗] TEST 3 FAILED: Could not read game memory (got: 0x" << std::hex << testDword << std::dec << ")" << std::endl;
            }
        }

        std::cout << "[*] ========================================\n" << std::endl;
        return true;
    }

    // Read function using CPUZ driver with virtual-to-physical translation
    static bool read(const void* address, void* buffer, DWORD64 size) {
        if (!address || !buffer || size == 0) return false;

        debugStats.totalReads++;

        uint64_t currentVirtualAddr = reinterpret_cast<uint64_t>(address);
        uint8_t* out = reinterpret_cast<uint8_t*>(buffer);
        uint64_t remaining = size;
        bool overallSuccess = true;

        while (remaining > 0) {
            DWORD toRead = (DWORD)(remaining > 1024 ? 1024 : remaining);

            // Convert virtual address to physical using the page table walker
            debugStats.lastVirtualAddress = currentVirtualAddr;
            DWORD64 physicalAddr = Kernel::VirtualToPhysical(currentVirtualAddr);
            debugStats.lastPhysicalAddress = physicalAddr;
            debugStats.lastReadSize = toRead;

            if (physicalAddr == 0) {
                // Translation failed for this address
                debugStats.translationFailures++;
                debugStats.lastReadSuccess = false;
                debugStats.lastError = "VirtualToPhysical returned 0";
                overallSuccess = false;
                break;
            }

            debugStats.translationSuccesses++;

            std::vector<BYTE> data = CPUZ::readPhysicalMemory(physicalAddr, toRead);
            if (data.empty()) {
                debugStats.lastReadSuccess = false;
                debugStats.lastError = "Physical memory read returned empty";
                overallSuccess = false;
                break;
            }

            memcpy(out, data.data(), toRead);
            currentVirtualAddr += toRead;
            out += toRead;
            remaining -= toRead;
        }

        if (overallSuccess) {
            debugStats.successfulReads++;
            debugStats.lastReadSuccess = true;
            debugStats.lastError = "";
        }
        else {
            debugStats.failedReads++;
        }

        totalReads++;
        return overallSuccess;
    }

    static bool read(DWORD64 address, void* buffer, DWORD64 size) {
        return read(reinterpret_cast<void*>(address), buffer, size);
    }

    template <typename T>
    static T read(void* address) {
        T buffer{};
        read(address, &buffer, sizeof(T));
        return buffer;
    }

    template <typename T>
    static T read(uint64_t address) {
        return read<T>(reinterpret_cast<void*>(address));
    }

    static std::string read_string(DWORD_PTR address, size_t max_length = 256) {
        std::string result;
        result.reserve(max_length);
        for (size_t i = 0; i < max_length; ++i) {
            char c = read<char>(address + i);
            if (c == '\0' || c == 0) break;
            result += c;
        }
        return result;
    }

    static bool IsValidPtrFast2(uintptr_t address) {
        if (!address) return false;
        if (address < 0x10000 || address > 0x7FFFFFFFFFFF) return false;
        return true;
    }

    static bool ReadRaw(uintptr_t address, void* buffer, size_t size) {
        if (!IsValidPtrFast2(address)) return false;
        return read(reinterpret_cast<void*>(address), buffer, (DWORD64)size);
    }

    // Write functions (CPU-Z driver doesn't support writing)
    static void write(void* address, const void* buffer, DWORD64 size) {
        std::cout << "[!] CPU-Z driver does not support write operations!" << std::endl;
    }

    static void write(DWORD64 address, DWORD64 buffer, DWORD64 size) {
        write(reinterpret_cast<void*>(address), reinterpret_cast<void*>(buffer), size);
    }

    template <typename T>
    static void write(void* address, const T& data) {
        write(address, &data, sizeof(T));
    }

    template <typename T>
    static void write(uint64_t address, const T& data) {
        write<T>(reinterpret_cast<void*>(address), data);
    }

    static bool IsValidPtrFast(void* ptr) {
        if (!ptr) return false;
        if (reinterpret_cast<uintptr_t>(ptr) <= 0x400000 ||
            reinterpret_cast<uintptr_t>(ptr) >= 0x7FFFFFFFFFFFULL) return false;
        return true;
    }

    static int32_t GetProcId(LPCTSTR process_name) {
        PROCESSENTRY32 pt;
        pt.dwSize = sizeof(PROCESSENTRY32);

        HANDLE hsnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
        if (hsnap == INVALID_HANDLE_VALUE) return 0;

        if (Process32First(hsnap, &pt)) {
            do {
                if (!_tcscmp(pt.szExeFile, process_name)) {
                    CloseHandle(hsnap);
                    processID = pt.th32ProcessID;
                    return processID;
                }
            } while (Process32Next(hsnap, &pt));
        }
        CloseHandle(hsnap);
        return 0;
    }

    static uintptr_t GetModule(HANDLE hProcess, const char* moduleName) {
        HMODULE hModules[1024];
        DWORD cbNeeded;

        if (EnumProcessModules(hProcess, hModules, sizeof(hModules), &cbNeeded)) {
            for (unsigned int i = 0; i < (cbNeeded / sizeof(HMODULE)); i++) {
                char szModName[MAX_PATH];
                if (GetModuleBaseNameA(hProcess, hModules[i], szModName, sizeof(szModName))) {
                    if (strcmp(szModName, moduleName) == 0) {
                        MODULEINFO modInfo;
                        if (GetModuleInformation(hProcess, hModules[i], &modInfo, sizeof(modInfo))) {
                            return reinterpret_cast<uintptr_t>(modInfo.lpBaseOfDll);
                        }
                    }
                }
            }
        }
        return 0;
    }
};