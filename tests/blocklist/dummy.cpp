// A harmless plugin for blocklist_test.cpp: it does nothing at all.
#include <windows.h>
extern "C" __declspec(dllexport) int nothing() { return 0; }
BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID) { return TRUE; }
