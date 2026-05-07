// Core/PageTableWalker.h
#pragma once
#include <windows.h>
#include <cstdint>
#include <vector>
#include <iostream>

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

    // Get PFN database from physical memory (you need kernel offsets for your Windows version)
    uint64_t GetPfnDatabase() {
        // For Windows 11 24H2 specific offsets
        // You'll need to update these based on your Windows build
        uint64_t ntosBase = FindNtoskrnlBase();
        if (!ntosBase) return 0;

        // These offsets are for Windows 11 24H2 (build 26100)
        // Use a PDB parser or hardcode based on your Windows version
        uint64_t mmPfnDatabaseOffset = 0xE6C840;  // Update this!

        uint64_t mmPfnDatabasePtr = ntosBase + mmPfnDatabaseOffset;
        return ReadPhysicalMemory<uint64_t>(mmPfnDatabasePtr);
    }

    uint64_t FindNtoskrnlBase() {
        // Scan physical memory for ntoskrnl.exe signature
        // This is complex - for now, use a fallback or hardcode based on Windows build
        return 0xFFFFF80000000000;  // Placeholder
    }

    // Decrypt EPROCESS PFN (Windows 11 24H2 specific)
    uint64_t DecryptEprocessPfn(uint64_t pfnEntry) {
        // Read the encrypted EPROCESS pointer from PFN database
        uint64_t encryptedData = ReadPhysicalMemory<uint64_t>(pfnEntry + 0x24);
        uint64_t decrypted = ((encryptedData & 0x3FF0000) << 0xF) |
            ((ReadPhysicalMemory<uint64_t>(pfnEntry) >> 1) & 0x7FFFFFFF);
        return decrypted | 0xFFFF800000000000;
    }

    template<typename T>
    T ReadPhysicalMemory(uint64_t physicalAddress) {
        T result = {};
        CPUZ::readPhysicalMemoryRaw(physicalAddress, &result, sizeof(T));
        return result;
    }

public:
    PageTableWalker() {
        // Initialize physical memory block
        uint64_t mmPhysicalMemoryBlockPtr = FindMmPhysicalMemoryBlock();
        if (mmPhysicalMemoryBlockPtr) {
            physicalMemoryBlock = ReadPhysicalMemory<PHYSICAL_MEMORY_DESCRIPTOR>(mmPhysicalMemoryBlockPtr);
        }
    }

    uint64_t FindMmPhysicalMemoryBlock() {
        // Search for MmPhysicalMemoryBlock in kernel physical memory
        // This requires scanning - for now, return appropriate address
        return 0;  // Placeholder
    }

    // Convert virtual address to physical using CR3
    uint64_t VirtualToPhysical(uint64_t cr3, uint64_t virtualAddress) {
        // Page table offsets
        int pml4Index = (virtualAddress >> 39) & 0x1FF;
        int pdpIndex = (virtualAddress >> 30) & 0x1FF;
        int pdIndex = (virtualAddress >> 21) & 0x1FF;
        int ptIndex = (virtualAddress >> 12) & 0x1FF;
        int pageOffset = virtualAddress & 0xFFF;

        // Read PML4 entry
        uint64_t pml4e = ReadPhysicalMemory<uint64_t>(cr3 + (pml4Index * 8));
        if (!(pml4e & 1)) return 0;  // Present bit not set

        // Read PDP entry
        uint64_t pdp = (pml4e & 0x7FFFFFFFFFFFF000);  // Physical address of PDP table
        uint64_t pdpe = ReadPhysicalMemory<uint64_t>(pdp + (pdpIndex * 8));
        if (!(pdpe & 1)) return 0;

        // Check for 1GB page
        if (pdpe & 0x80) {
            // 1GB page
            return (pdpe & 0x7FFFFFFFFFFFC000) + (virtualAddress & 0x3FFFFFFF);
        }

        // Read PD entry
        uint64_t pd = (pdpe & 0x7FFFFFFFFFFFF000);
        uint64_t pde = ReadPhysicalMemory<uint64_t>(pd + (pdIndex * 8));
        if (!(pde & 1)) return 0;

        // Check for 2MB page
        if (pde & 0x80) {
            // 2MB page
            return (pde & 0x7FFFFFFFFFFFE000) + (virtualAddress & 0x1FFFFF);
        }

        // Read PT entry
        uint64_t pt = (pde & 0x7FFFFFFFFFFFF000);
        uint64_t pte = ReadPhysicalMemory<uint64_t>(pt + (ptIndex * 8));
        if (!(pte & 1)) return 0;

        // 4KB page
        return (pte & 0x7FFFFFFFFFFFF000) + pageOffset;
    }

    // Get CR3 for a process by scanning PFN database
    uint64_t GetProcessCr3(uint32_t pid) {
        if (!pfnDatabase) {
            pfnDatabase = GetPfnDatabase();
            if (!pfnDatabase) return 0;
        }

        // Calculate total pages from physical memory block
        uint64_t totalPages = physicalMemoryBlock.NumberOfPages;
        uint64_t physicalRunsBase = FindMmPhysicalMemoryBlock() + offsetof(PHYSICAL_MEMORY_DESCRIPTOR, Run);

        for (int i = 0; i < physicalMemoryBlock.NumberOfRuns; i++) {
            PHYSICAL_MEMORY_RUN run = ReadPhysicalMemory<PHYSICAL_MEMORY_RUN>(physicalRunsBase + i * sizeof(PHYSICAL_MEMORY_RUN));

            for (uint64_t pfn = run.BasePage; pfn < run.BasePage + run.PageCount; pfn++) {
                uint64_t pfnEntry = pfnDatabase + pfn * 0x30;  // PFN entry size is 0x30 on Windows 11
                uint64_t decryptedEprocess = DecryptEprocessPfn(pfnEntry);

                if (decryptedEprocess && decryptedEprocess > 0xFFFF800000000000) {
                    // Read PID from EPROCESS
                    uint64_t pidPhysical = VirtualToPhysical(pfn << 12, decryptedEprocess + 0x440);  // UniqueProcessId offset
                    uint32_t foundPid = ReadPhysicalMemory<uint32_t>(pidPhysical);

                    if (foundPid == pid) {
                        // Found the process, get its CR3 (DirectoryTableBase)
                        uint64_t cr3Physical = VirtualToPhysical(pfn << 12, decryptedEprocess + 0x28);  // DirectoryTableBase offset
                        return ReadPhysicalMemory<uint64_t>(cr3Physical);
                    }
                }
            }
        }

        return 0;
    }
};