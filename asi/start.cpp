// WinIV: the .asi itself, a 32-bit library that an ASI loader opens when the game starts. See start.h.
#include "start.h"
BOOL WINAPI DllMain(HINSTANCE self, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(self); auto base = reinterpret_cast<uint8_t*>(GetModuleHandleW(nullptr)); auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base); auto pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
    if (dos->e_magic == IMAGE_DOS_SIGNATURE && pe->Signature == IMAGE_NT_SIGNATURE) start::install(base, pe->OptionalHeader.SizeOfImage); return TRUE;
}
