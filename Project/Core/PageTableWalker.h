// Core/PageTableWalker.h
#pragma once
#include <windows.h>
#include <cstdint>
#include <vector>
#include <iostream>
#include "../Driver/Driver.hpp"

// Physical memory run structure from Windows kernel
struct PHYSICAL_MEMORY_RUN {
    uint64_t BasePage;  // Page Frame Number (PFN), not address
    uint64_t PageCount;
};

struct PHYSICAL_MEMORY_DESCRIPTOR {
    uint32_t NumberOfRuns;
    uint64_t NumberOfPages;
    PHYSICAL_MEMORY_RUN Run[1];
};

// Process information
struct ProcessInfo {
    uint64_t cr3;           // Directory table base (physical address)
    uint64_t baseAddress;   // Process base address
    uint32_t pid;
};

class PageTableWalker {
private:
    uint64_t kernelBase;
    uint64_t pfnDatabase;
    uint64_t physicalMemoryBlockPtr;
    PHYSICAL_MEMORY_DESCRIPTOR physicalMemoryBlock;
    bool initialized;
    DWORD targetPid;

    // Read physical memory using CPUZ driver
    template<typename T>
    T ReadPhysicalMemory(uint64_t physicalAddress) {
        T result = {};
        if (physicalAddress == 0) return result;
        CPUZ::readPhysicalMemoryRaw(physicalAddress, &result, sizeof(T));
        return result;
    }

    // Get PFN database from physical memory
    uint64_t GetPfnDatabase() {
        // Try to find MmPfnDatabase by scanning
        uint64_t ntosBase = FindNtoskrnlBase();
        if (!ntosBase) return 0;

        // These offsets are for Windows 11 (update based on your build)
        // You can find these using a tool like WinDbg
        uint64_t mmPfnDatabaseOffset = 0xE6C840;  // Update this for your Windows version

        uint64_t mmPfnDatabasePtr = ntosBase + mmPfnDatabaseOffset;
        uint64_t result = ReadPhysicalMemory<uint64_t>(mmPfnDatabasePtr);

        std::cout << "[*] MmPfnDatabase at physical address: 0x" << std::hex << result << std::dec << std::endl;
        return result;
    }

    uint64_t FindNtoskrnlBase() {
        // Scan physical memory for ntoskrnl.exe signature
        // For now, use a common base address (this is a placeholder)
        // In a real implementation, you'd scan physical memory for the MZ header

        std::cout << "[*] Looking for ntoskrnl.exe in physical memory..." << std::endl;

        // Typical kernel base on most systems
        // This is a fallback - you may need to adjust for your system
        for (uint64_t addr = 0x100000; addr < 0x10000000; addr += 0x1000) {
            char buffer[16] = { 0 };
            if (CPUZ::readPhysicalMemoryRaw(addr, buffer, 16)) {
                // Check for MZ header
                if (buffer[0] == 'M' && buffer[1] == 'Z') {
                    std::cout << "[*] Found potential kernel MZ header at physical: 0x" << std::hex << addr << std::dec << std::endl;
                    return addr;
                }
            }
        }

        // Fallback to common kernel physical address
        return 0xFFFFF80000000000;
    }

    // Decrypt EPROCESS PFN (Windows 11 24H2 specific)
    uint64_t DecryptEprocessPfn(uint64_t pfnEntry) {
        // Read the encrypted EPROCESS pointer from PFN database
        uint64_t encryptedData = ReadPhysicalMemory<uint64_t>(pfnEntry + 0x24);
        uint64_t firstHalf = ReadPhysicalMemory<uint64_t>(pfnEntry) >> 1;
        uint64_t secondHalf = (encryptedData & 0x3FF0000) << 0xF;
        uint64_t decrypted = (firstHalf & 0x7FFFFFFF) | secondHalf;
        return decrypted | 0xFFFF800000000000;
    }

    uint64_t FindMmPhysicalMemoryBlock() {
        // Scan for MmPhysicalMemoryBlock signature
        // This is a placeholder - you need to find the actual offset
        std::cout << "[*] Looking for MmPhysicalMemoryBlock..." << std::endl;

        // Try to find it by scanning kernel physical memory
        for (uint64_t addr = 0x100000; addr < 0x2000000; addr += 0x1000) {
            uint64_t value = ReadPhysicalMemory<uint64_t>(addr);
            // Check if this looks like a valid physical memory block pointer
            if (value > 0 && value < 0x100000000) {
                PHYSICAL_MEMORY_DESCRIPTOR test = ReadPhysicalMemory<PHYSICAL_MEMORY_DESCRIPTOR>(value);
                if (test.NumberOfRuns > 0 && test.NumberOfRuns < 1000 && test.NumberOfPages > 0) {
                    std::cout << "[*] Found MmPhysicalMemoryBlock at physical: 0x" << std::hex << value << std::dec << std::endl;
                    return value;
                }
            }
        }
        return 0;
    }

public:
    PageTableWalker() : kernelBase(0), pfnDatabase(0), physicalMemoryBlockPtr(0), initialized(false), targetPid(0) {
        std::cout << "[*] Initializing PageTableWalker..." << std::endl;

        physicalMemoryBlockPtr = FindMmPhysicalMemoryBlock();
        if (physicalMemoryBlockPtr) {
            physicalMemoryBlock = ReadPhysicalMemory<PHYSICAL_MEMORY_DESCRIPTOR>(physicalMemoryBlockPtr);
            std::cout << "[*] Physical memory runs: " << physicalMemoryBlock.NumberOfRuns << std::endl;
            initialized = true;
        }

        pfnDatabase = GetPfnDatabase();
        if (pfnDatabase) {
            std::cout << "[+] PFN Database found at physical: 0x" << std::hex << pfnDatabase << std::dec << std::endl;
        }
    }

    // Set the process ID to work with
    void SetProcessId(DWORD pid) {
        targetPid = pid;
        std::cout << "[*] PageTableWalker targeting PID: " << pid << std::endl;
    }

    // Convert virtual address to physical using CR3
    uint64_t VirtualToPhysical(uint64_t cr3, uint64_t virtualAddress) {
        if (cr3 == 0 || virtualAddress == 0) return 0;

        // Page table offsets (x64)
        int pml4Index = (virtualAddress >> 39) & 0x1FF;
        int pdpIndex = (virtualAddress >> 30) & 0x1FF;
        int pdIndex = (virtualAddress >> 21) & 0x1FF;
        int ptIndex = (virtualAddress >> 12) & 0x1FF;
        int pageOffset = virtualAddress & 0xFFF;

        // Read PML4 entry
        uint64_t pml4e = ReadPhysicalMemory<uint64_t>(cr3 + (pml4Index * 8));
        if (!(pml4e & 1)) return 0;  // Present bit not set

        // Read PDP entry
        uint64_t pdp = (pml4e & 0x7FFFFFFFFFFFF000);
        uint64_t pdpe = ReadPhysicalMemory<uint64_t>(pdp + (pdpIndex * 8));
        if (!(pdpe & 1)) return 0;

        // Check for 1GB page
        if (pdpe & 0x80) {
            return (pdpe & 0x7FFFFFFFFFFFC000) + (virtualAddress & 0x3FFFFFFF);
        }

        // Read PD entry
        uint64_t pd = (pdpe & 0x7FFFFFFFFFFFF000);
        uint64_t pde = ReadPhysicalMemory<uint64_t>(pd + (pdIndex * 8));
        if (!(pde & 1)) return 0;

        // Check for 2MB page
        if (pde & 0x80) {
            return (pde & 0x7FFFFFFFFFFFE000) + (virtualAddress & 0x1FFFFF);
        }

        // Read PT entry
        uint64_t pt = (pde & 0x7FFFFFFFFFFFF000);
        uint64_t pte = ReadPhysicalMemory<uint64_t>(pt + (ptIndex * 8));
        if (!(pte & 1)) return 0;

        // 4KB page
        return (pte & 0x7FFFFFFFFFFFF000) + pageOffset;
    }

    // Get CR3 for the target process by scanning PFN database
    uint64_t GetProcessCr3() {
        if (targetPid == 0) {
            std::cout << "[!] No process ID set for PageTableWalker" << std::endl;
            return 0;
        }

        if (!pfnDatabase) {
            std::cout << "[!] PFN Database not found" << std::endl;
            return 0;
        }

        if (!physicalMemoryBlockPtr) {
            std::cout << "[!] Physical memory block not found" << std::endl;
            return 0;
        }

        std::cout << "[*] Scanning PFN database for PID: " << targetPid << std::endl;

        uint64_t physicalRunsBase = physicalMemoryBlockPtr + offsetof(PHYSICAL_MEMORY_DESCRIPTOR, Run);

        for (int i = 0; i < physicalMemoryBlock.NumberOfRuns; i++) {
            PHYSICAL_MEMORY_RUN run = ReadPhysicalMemory<PHYSICAL_MEMORY_RUN>(physicalRunsBase + i * sizeof(PHYSICAL_MEMORY_RUN));

            uint64_t startPage = run.BasePage;
            uint64_t endPage = startPage + run.PageCount;

            for (uint64_t pfn = startPage; pfn < endPage; pfn++) {
                uint64_t pfnEntry = pfnDatabase + (pfn * 0x30);  // PFN entry size is 0x30 on Windows 11
                uint64_t decryptedEprocess = DecryptEprocessPfn(pfnEntry);

                if (decryptedEprocess && decryptedEprocess > 0xFFFF800000000000) {
                    // Try to read PID from EPROCESS
                    // Map the physical page
                    uint64_t physicalPage = pfn << 12;

                    // Read PID from EPROCESS (offset 0x440 is UniqueProcessId)
                    uint32_t foundPid = ReadPhysicalMemory<uint32_t>(physicalPage + 0x440);

                    if (foundPid == targetPid) {
                        std::cout << "[+] Found EPROCESS for PID " << targetPid << " at PFN: " << pfn << std::endl;

                        // Read CR3 from EPROCESS (offset 0x28 is DirectoryTableBase)
                        uint64_t cr3 = ReadPhysicalMemory<uint64_t>(physicalPage + 0x28);
                        std::cout << "[+] CR3 (DirectoryTableBase): 0x" << std::hex << cr3 << std::dec << std::endl;
                        return cr3;
                    }
                }
            }
        }

        std::cout << "[!] Could not find CR3 for PID: " << targetPid << std::endl;
        return 0;
    }

    bool IsInitialized() { return initialized; }
};