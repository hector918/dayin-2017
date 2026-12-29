// Test-only StarLibDriver ABI fixture. Never ship this DLL.
#include <windows.h>
static int calls;
extern "C" {
__declspec(dllexport) int __cdecl OpenBrailleDisplay(){return 1;}
__declspec(dllexport) int __cdecl GetBtn(){return calls==1?45:0;}
__declspec(dllexport) void __cdecl ShowBraille(const unsigned char* page){
    if(page[0]==1&&page[39]==1)calls=1;else calls=2;
}
__declspec(dllexport) void __cdecl CloseBrailleDisplay(){}
}
