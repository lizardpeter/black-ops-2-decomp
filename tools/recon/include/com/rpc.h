// tools/recon/include/com/rpc.h: what the Direct3D 12 headers (directx/d3d12.h) want of the Windows SDK's COM headers, for a build
// that has none: the macros of an interface's declaration and IUnknown. Only on the Direct3D 12 build's include path.
#pragma once
#include <windows.h>

typedef GUID CLSID;
typedef const GUID &REFGUID;
typedef const IID &REFIID;
typedef const CLSID &REFCLSID;
typedef long HRESULT;

#define __RPCNDR_H_VERSION__ 500
#define interface struct
#define MIDL_INTERFACE(id) struct __declspec(uuid(id)) __declspec(novtable)
#define DECLSPEC_UUID(id) __declspec(uuid(id))
#ifndef STDMETHODCALLTYPE
#define STDMETHODCALLTYPE __stdcall
#endif
#define SUCCEEDED(result) ((HRESULT)(result) >= 0)
#define FAILED(result) ((HRESULT)(result) < 0)
#define EXTERN_C extern "C"
#define BEGIN_INTERFACE
#define END_INTERFACE
#define DEFINE_ENUM_FLAG_OPERATORS(T) \
	extern "C++" inline constexpr T operator|(T a, T b) { return T(unsigned(a) | unsigned(b)); } \
	extern "C++" inline constexpr T operator&(T a, T b) { return T(unsigned(a) & unsigned(b)); } \
	extern "C++" inline constexpr T operator~(T a) { return T(~unsigned(a)); } \
	extern "C++" inline T &operator|=(T &a, T b) { return a = a | b; } \
	extern "C++" inline T &operator&=(T &a, T b) { return a = a & b; }
// the interface marshalling a COM proxy would use
typedef void *RPC_IF_HANDLE;
typedef const char *LPCSTR;
typedef void *LPVOID;
typedef const void *LPCVOID;
typedef unsigned long long UINT64;
typedef long long INT64;
typedef int INT;
typedef signed char INT8;
typedef long long LONG_PTR;
typedef GUID UUID;
typedef unsigned char BYTE;
typedef unsigned char UINT8;
typedef unsigned short UINT16;
typedef float FLOAT;
#define PURE = 0
#define THIS_
#define THIS void
#define STDMETHOD(method) virtual HRESULT __stdcall method
#define STDMETHOD_(type, method) virtual type __stdcall method
#define DECLARE_INTERFACE(name) struct name
#define DEFINE_GUID(name, ...) extern "C" const GUID name

// source annotations
#define _Always_(...)
#define _COM_Outptr_
#define _COM_Outptr_opt_
#define _Field_size_bytes_full_(...)
#define _Field_size_bytes_full_opt_(...)
#define _Field_size_full_(...)
#define _In_
#define _In_count_(...)
#define _In_opt_
#define _In_opt_count_(...)
#define _In_range_(...)
#define _In_reads_(...)
#define _In_reads_bytes_(...)
#define _In_reads_bytes_opt_(...)
#define _In_reads_opt_(...)
#define _In_z_
#define _Inexpressible_(...)
#define _Inout_
#define _Inout_opt_
#define _Inout_updates_bytes_(...)
#define _Out_
#define _Out_opt_
#define _Out_writes_(...)
#define _Out_writes_bytes_(...)
#define _Out_writes_bytes_opt_(...)
#define _Out_writes_opt_(...)
#define _Outptr_opt_result_bytebuffer_(...)

MIDL_INTERFACE("00000000-0000-0000-C000-000000000046") IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **object) = 0;
	virtual ULONG STDMETHODCALLTYPE AddRef() = 0;
	virtual ULONG STDMETHODCALLTYPE Release() = 0;
};
