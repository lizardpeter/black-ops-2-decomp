/* all libpng needs of the Windows and C runtime headers beyond tools/recon/include: how it stops a program whose error
   handler returns (the reader's never does) */
__declspec(noreturn) void __stdcall ExitProcess(unsigned int code);
__declspec(noreturn) void abort(void);
