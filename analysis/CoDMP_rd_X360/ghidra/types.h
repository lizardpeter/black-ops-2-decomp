typedef unsigned char   undefined;

typedef unsigned char    bool;
typedef unsigned char    byte;
typedef unsigned int    dword;
typedef unsigned long long    GUID;
typedef pointer32 ImageBaseOffset32;

typedef long long    longlong;
typedef unsigned char    uchar;
typedef unsigned int    uint;
typedef unsigned long    ulong;
typedef unsigned long long    ulonglong;
typedef unsigned char    undefined1;
typedef unsigned short    undefined2;
typedef unsigned int    undefined4;
typedef unsigned long long    undefined8;
typedef unsigned short    ushort;
typedef short    wchar_t;
typedef unsigned short    word;
typedef ulonglong __uint64;

typedef unsigned short    wchar16;
typedef struct hks hks, *Phks;

struct hks { /* PlaceHolder Class Structure */
};

typedef struct type_info type_info, *Ptype_info;

struct type_info { /* PlaceHolder Class Structure */
};

typedef struct OAPIPELINE OAPIPELINE, *POAPIPELINE;

struct OAPIPELINE { /* PlaceHolder Class Structure */
};

typedef struct _OVERLAPPED _OVERLAPPED, *P_OVERLAPPED;

typedef ulong ULONG_PTR;

typedef union _union_518 _union_518, *P_union_518;

typedef void *HANDLE;

typedef struct _struct_519 _struct_519, *P_struct_519;

typedef void *PVOID;

typedef ulong DWORD;

struct _struct_519 {
    DWORD Offset;
    DWORD OffsetHigh;
};

union _union_518 {
    struct _struct_519 s;
    PVOID Pointer;
};

struct _OVERLAPPED {
    ULONG_PTR Internal;
    ULONG_PTR InternalHigh;
    union _union_518 u;
    HANDLE hEvent;
};

typedef struct _SECURITY_ATTRIBUTES _SECURITY_ATTRIBUTES, *P_SECURITY_ATTRIBUTES;

typedef void *LPVOID;

typedef int BOOL;

struct _SECURITY_ATTRIBUTES {
    DWORD nLength;
    LPVOID lpSecurityDescriptor;
    BOOL bInheritHandle;
};

typedef struct _SYSTEMTIME _SYSTEMTIME, *P_SYSTEMTIME;

typedef struct _SYSTEMTIME SYSTEMTIME;

typedef ushort WORD;

struct _SYSTEMTIME {
    WORD wYear;
    WORD wMonth;
    WORD wDayOfWeek;
    WORD wDay;
    WORD wHour;
    WORD wMinute;
    WORD wSecond;
    WORD wMilliseconds;
};

typedef struct _TIME_ZONE_INFORMATION _TIME_ZONE_INFORMATION, *P_TIME_ZONE_INFORMATION;

typedef struct _TIME_ZONE_INFORMATION *LPTIME_ZONE_INFORMATION;

typedef long LONG;

typedef wchar_t WCHAR;

struct _TIME_ZONE_INFORMATION {
    LONG Bias;
    WCHAR StandardName[32];
    SYSTEMTIME StandardDate;
    LONG StandardBias;
    WCHAR DaylightName[32];
    SYSTEMTIME DaylightDate;
    LONG DaylightBias;
};

typedef union _LARGE_INTEGER _LARGE_INTEGER, *P_LARGE_INTEGER;

typedef union _LARGE_INTEGER LARGE_INTEGER;

typedef DWORD (*LPPROGRESS_ROUTINE)(LARGE_INTEGER, LARGE_INTEGER, LARGE_INTEGER, LARGE_INTEGER, DWORD, DWORD, HANDLE, HANDLE, LPVOID);

typedef struct _struct_19 _struct_19, *P_struct_19;

typedef struct _struct_20 _struct_20, *P_struct_20;

typedef double LONGLONG;

struct _struct_20 {
    DWORD LowPart;
    LONG HighPart;
};

struct _struct_19 {
    DWORD LowPart;
    LONG HighPart;
};

union _LARGE_INTEGER {
    struct _struct_19 s;
    struct _struct_20 u;
    LONGLONG QuadPart;
};

typedef struct _WIN32_FIND_DATAA _WIN32_FIND_DATAA, *P_WIN32_FIND_DATAA;

typedef struct _FILETIME _FILETIME, *P_FILETIME;

typedef struct _FILETIME FILETIME;

typedef char CHAR;

struct _FILETIME {
    DWORD dwLowDateTime;
    DWORD dwHighDateTime;
};

struct _WIN32_FIND_DATAA {
    DWORD dwFileAttributes;
    FILETIME ftCreationTime;
    FILETIME ftLastAccessTime;
    FILETIME ftLastWriteTime;
    DWORD nFileSizeHigh;
    DWORD nFileSizeLow;
    DWORD dwReserved0;
    DWORD dwReserved1;
    CHAR cFileName[260];
    CHAR cAlternateFileName[14];
};

typedef struct _RTL_CRITICAL_SECTION _RTL_CRITICAL_SECTION, *P_RTL_CRITICAL_SECTION;

typedef struct _RTL_CRITICAL_SECTION RTL_CRITICAL_SECTION;

typedef RTL_CRITICAL_SECTION CRITICAL_SECTION;

typedef struct _RTL_CRITICAL_SECTION_DEBUG _RTL_CRITICAL_SECTION_DEBUG, *P_RTL_CRITICAL_SECTION_DEBUG;

typedef struct _RTL_CRITICAL_SECTION_DEBUG *PRTL_CRITICAL_SECTION_DEBUG;

typedef struct _LIST_ENTRY _LIST_ENTRY, *P_LIST_ENTRY;

typedef struct _LIST_ENTRY LIST_ENTRY;

struct _RTL_CRITICAL_SECTION {
    PRTL_CRITICAL_SECTION_DEBUG DebugInfo;
    LONG LockCount;
    LONG RecursionCount;
    HANDLE OwningThread;
    HANDLE LockSemaphore;
    ULONG_PTR SpinCount;
};

struct _LIST_ENTRY {
    struct _LIST_ENTRY *Flink;
    struct _LIST_ENTRY *Blink;
};

struct _RTL_CRITICAL_SECTION_DEBUG {
    WORD Type;
    WORD CreatorBackTraceIndex;
    struct _RTL_CRITICAL_SECTION *CriticalSection;
    LIST_ENTRY ProcessLocksList;
    DWORD EntryCount;
    DWORD ContentionCount;
    DWORD Flags;
    WORD CreatorBackTraceIndexHigh;
    WORD SpareWORD;
};

typedef struct _MEMORYSTATUS _MEMORYSTATUS, *P_MEMORYSTATUS;

typedef ULONG_PTR SIZE_T;

struct _MEMORYSTATUS {
    DWORD dwLength;
    DWORD dwMemoryLoad;
    SIZE_T dwTotalPhys;
    SIZE_T dwAvailPhys;
    SIZE_T dwTotalPageFile;
    SIZE_T dwAvailPageFile;
    SIZE_T dwTotalVirtual;
    SIZE_T dwAvailVirtual;
};

typedef DWORD (*PTHREAD_START_ROUTINE)(LPVOID);

typedef PTHREAD_START_ROUTINE LPTHREAD_START_ROUTINE;

typedef struct _OVERLAPPED *LPOVERLAPPED;

typedef struct _SECURITY_ATTRIBUTES *LPSECURITY_ATTRIBUTES;

typedef struct _WIN32_FIND_DATAA *LPWIN32_FIND_DATAA;

typedef enum _GET_FILEEX_INFO_LEVELS {
    GetFileExInfoStandard=0,
    GetFileExMaxInfoLevel=1
} _GET_FILEEX_INFO_LEVELS;

typedef struct _MEMORYSTATUS *LPMEMORYSTATUS;

typedef enum _GET_FILEEX_INFO_LEVELS GET_FILEEX_INFO_LEVELS;

typedef struct _RTL_CRITICAL_SECTION *PRTL_CRITICAL_SECTION;

typedef PRTL_CRITICAL_SECTION LPCRITICAL_SECTION;

typedef struct _EXCEPTION_POINTERS _EXCEPTION_POINTERS, *P_EXCEPTION_POINTERS;

typedef LONG (*PTOP_LEVEL_EXCEPTION_FILTER)(struct _EXCEPTION_POINTERS *);

typedef struct _EXCEPTION_RECORD _EXCEPTION_RECORD, *P_EXCEPTION_RECORD;

typedef struct _EXCEPTION_RECORD EXCEPTION_RECORD;

typedef EXCEPTION_RECORD *PEXCEPTION_RECORD;

typedef struct _CONTEXT _CONTEXT, *P_CONTEXT;

typedef struct _CONTEXT CONTEXT;

typedef CONTEXT *PCONTEXT;

typedef struct _FLOATING_SAVE_AREA _FLOATING_SAVE_AREA, *P_FLOATING_SAVE_AREA;

typedef struct _FLOATING_SAVE_AREA FLOATING_SAVE_AREA;

typedef uchar BYTE;

struct _FLOATING_SAVE_AREA {
    DWORD ControlWord;
    DWORD StatusWord;
    DWORD TagWord;
    DWORD ErrorOffset;
    DWORD ErrorSelector;
    DWORD DataOffset;
    DWORD DataSelector;
    BYTE RegisterArea[80];
    DWORD Cr0NpxState;
};

struct _CONTEXT {
    DWORD ContextFlags;
    DWORD Dr0;
    DWORD Dr1;
    DWORD Dr2;
    DWORD Dr3;
    DWORD Dr6;
    DWORD Dr7;
    FLOATING_SAVE_AREA FloatSave;
    DWORD SegGs;
    DWORD SegFs;
    DWORD SegEs;
    DWORD SegDs;
    DWORD Edi;
    DWORD Esi;
    DWORD Ebx;
    DWORD Edx;
    DWORD Ecx;
    DWORD Eax;
    DWORD Ebp;
    DWORD Eip;
    DWORD SegCs;
    DWORD EFlags;
    DWORD Esp;
    DWORD SegSs;
    BYTE ExtendedRegisters[512];
};

struct _EXCEPTION_RECORD {
    DWORD ExceptionCode;
    DWORD ExceptionFlags;
    struct _EXCEPTION_RECORD *ExceptionRecord;
    PVOID ExceptionAddress;
    DWORD NumberParameters;
    ULONG_PTR ExceptionInformation[15];
};

struct _EXCEPTION_POINTERS {
    PEXCEPTION_RECORD ExceptionRecord;
    PCONTEXT ContextRecord;
};

typedef void (*PTIMERAPCROUTINE)(LPVOID, DWORD, DWORD);

typedef struct _SYSTEMTIME *LPSYSTEMTIME;

typedef PTOP_LEVEL_EXCEPTION_FILTER LPTOP_LEVEL_EXCEPTION_FILTER;

typedef struct _MEMORY_BASIC_INFORMATION _MEMORY_BASIC_INFORMATION, *P_MEMORY_BASIC_INFORMATION;

struct _MEMORY_BASIC_INFORMATION {
    PVOID BaseAddress;
    PVOID AllocationBase;
    DWORD AllocationProtect;
    SIZE_T RegionSize;
    DWORD State;
    DWORD Protect;
    DWORD Type;
};

typedef union _ULARGE_INTEGER _ULARGE_INTEGER, *P_ULARGE_INTEGER;

typedef union _ULARGE_INTEGER ULARGE_INTEGER;

typedef struct _struct_22 _struct_22, *P_struct_22;

typedef struct _struct_23 _struct_23, *P_struct_23;

typedef double ULONGLONG;

struct _struct_23 {
    DWORD LowPart;
    DWORD HighPart;
};

struct _struct_22 {
    DWORD LowPart;
    DWORD HighPart;
};

union _ULARGE_INTEGER {
    struct _struct_22 s;
    struct _struct_23 u;
    ULONGLONG QuadPart;
};

typedef WCHAR *LPWSTR;

typedef WCHAR *LPCWSTR;

typedef CHAR *LPCSTR;

typedef struct _MEMORY_BASIC_INFORMATION *PMEMORY_BASIC_INFORMATION;

typedef LONG *PLONG;

typedef ULARGE_INTEGER *PULARGE_INTEGER;

typedef LARGE_INTEGER *PLARGE_INTEGER;

typedef CHAR *LPSTR;

typedef struct IMAGE_DOS_HEADER IMAGE_DOS_HEADER, *PIMAGE_DOS_HEADER;

struct IMAGE_DOS_HEADER {
    char e_magic[2]; /* Magic number */
    word e_cblp; /* Bytes of last page */
    word e_cp; /* Pages in file */
    word e_crlc; /* Relocations */
    word e_cparhdr; /* Size of header in paragraphs */
    word e_minalloc; /* Minimum extra paragraphs needed */
    word e_maxalloc; /* Maximum extra paragraphs needed */
    word e_ss; /* Initial (relative) SS value */
    word e_sp; /* Initial SP value */
    word e_csum; /* Checksum */
    word e_ip; /* Initial IP value */
    word e_cs; /* Initial (relative) CS value */
    word e_lfarlc; /* File address of relocation table */
    word e_ovno; /* Overlay number */
    word e_res[4][4]; /* Reserved words */
    word e_oemid; /* OEM identifier (for e_oeminfo) */
    word e_oeminfo; /* OEM information; e_oemid specific */
    word e_res2[10][10]; /* Reserved words */
    dword e_lfanew; /* File address of new exe header */
    byte e_program[64]; /* Actual DOS program */
};

typedef struct tm tm, *Ptm;

struct tm {
    int tm_sec;
    int tm_min;
    int tm_hour;
    int tm_mday;
    int tm_mon;
    int tm_year;
    int tm_wday;
    int tm_yday;
    int tm_isdst;
};

typedef long clock_t;

typedef uint UINT_PTR;

typedef void (*_PHNDLR)(int);

typedef struct DotNetPdbInfo DotNetPdbInfo, *PDotNetPdbInfo;

struct DotNetPdbInfo {
    char signature[4];
    GUID guid;
    dword age;
    char pdbpath[29];
};

typedef CRITICAL_SECTION _Rmtx;

typedef struct _exception _exception, *P_exception;

struct _exception {
    int type;
    char *name;
    double arg1;
    double arg2;
    double retval;
};

typedef struct _strflt _strflt, *P_strflt;

struct _strflt {
    int sign;
    int decpt;
    int flag;
    char *mantissa;
};

typedef struct _flt _flt, *P_flt;

struct _flt {
    int flags;
    int nbytes;
    long lval;
    double dval;
};

typedef struct _strflt *STRFLT;

typedef enum enum_3272 {
    INTRNCVT_OK=0,
    INTRNCVT_OVERFLOW=1,
    INTRNCVT_UNDERFLOW=2
} enum_3272;

typedef enum enum_3272 INTRNCVT_STATUS;

typedef struct _flt *FLT;

typedef struct _FILETIME *LPFILETIME;

typedef struct tagRECT tagRECT, *PtagRECT;

typedef struct tagRECT RECT;

struct tagRECT {
    LONG left;
    LONG top;
    LONG right;
    LONG bottom;
};

typedef int (*FARPROC)(void);

typedef HANDLE *LPHANDLE;

typedef DWORD *LPDWORD;

typedef struct HINSTANCE__ HINSTANCE__, *PHINSTANCE__;

struct HINSTANCE__ {
    int unused;
};

typedef struct tagRECT *LPRECT;

typedef BOOL *LPBOOL;

typedef struct HINSTANCE__ *HINSTANCE;

typedef void *LPCVOID;

typedef HINSTANCE HMODULE;

typedef HANDLE HLOCAL;

typedef long *LPLONG;

typedef uint UINT;

typedef struct IMAGE_DATA_DIRECTORY IMAGE_DATA_DIRECTORY, *PIMAGE_DATA_DIRECTORY;

struct IMAGE_DATA_DIRECTORY {
    ImageBaseOffset32 VirtualAddress;
    dword Size;
};

typedef struct IMAGE_OPTIONAL_HEADER32 IMAGE_OPTIONAL_HEADER32, *PIMAGE_OPTIONAL_HEADER32;

struct IMAGE_OPTIONAL_HEADER32 {
    word Magic;
    byte MajorLinkerVersion;
    byte MinorLinkerVersion;
    dword SizeOfCode;
    dword SizeOfInitializedData;
    dword SizeOfUninitializedData;
    ImageBaseOffset32 AddressOfEntryPoint;
    ImageBaseOffset32 BaseOfCode;
    ImageBaseOffset32 BaseOfData;
    pointer32 ImageBase;
    dword SectionAlignment;
    dword FileAlignment;
    word MajorOperatingSystemVersion;
    word MinorOperatingSystemVersion;
    word MajorImageVersion;
    word MinorImageVersion;
    word MajorSubsystemVersion;
    word MinorSubsystemVersion;
    dword Win32VersionValue;
    dword SizeOfImage;
    dword SizeOfHeaders;
    dword CheckSum;
    word Subsystem;
    word DllCharacteristics;
    dword SizeOfStackReserve;
    dword SizeOfStackCommit;
    dword SizeOfHeapReserve;
    dword SizeOfHeapCommit;
    dword LoaderFlags;
    dword NumberOfRvaAndSizes;
    struct IMAGE_DATA_DIRECTORY DataDirectory[16];
};

typedef struct IMAGE_SECTION_HEADER IMAGE_SECTION_HEADER, *PIMAGE_SECTION_HEADER;

typedef union Misc Misc, *PMisc;

typedef enum SectionFlags {
    IMAGE_SCN_TYPE_NO_PAD=8,
    IMAGE_SCN_RESERVED_0001=16,
    IMAGE_SCN_CNT_CODE=32,
    IMAGE_SCN_CNT_INITIALIZED_DATA=64,
    IMAGE_SCN_CNT_UNINITIALIZED_DATA=128,
    IMAGE_SCN_LNK_OTHER=256,
    IMAGE_SCN_LNK_INFO=512,
    IMAGE_SCN_RESERVED_0040=1024,
    IMAGE_SCN_LNK_REMOVE=2048,
    IMAGE_SCN_LNK_COMDAT=4096,
    IMAGE_SCN_GPREL=32768,
    IMAGE_SCN_MEM_16BIT=131072,
    IMAGE_SCN_MEM_PURGEABLE=131072,
    IMAGE_SCN_MEM_LOCKED=262144,
    IMAGE_SCN_MEM_PRELOAD=524288,
    IMAGE_SCN_ALIGN_1BYTES=1048576,
    IMAGE_SCN_ALIGN_2BYTES=2097152,
    IMAGE_SCN_ALIGN_4BYTES=3145728,
    IMAGE_SCN_ALIGN_8BYTES=4194304,
    IMAGE_SCN_ALIGN_16BYTES=5242880,
    IMAGE_SCN_ALIGN_32BYTES=6291456,
    IMAGE_SCN_ALIGN_64BYTES=7340032,
    IMAGE_SCN_ALIGN_128BYTES=8388608,
    IMAGE_SCN_ALIGN_256BYTES=9437184,
    IMAGE_SCN_ALIGN_512BYTES=10485760,
    IMAGE_SCN_ALIGN_1024BYTES=11534336,
    IMAGE_SCN_ALIGN_2048BYTES=12582912,
    IMAGE_SCN_ALIGN_4096BYTES=13631488,
    IMAGE_SCN_ALIGN_8192BYTES=14680064,
    IMAGE_SCN_LNK_NRELOC_OVFL=16777216,
    IMAGE_SCN_MEM_DISCARDABLE=33554432,
    IMAGE_SCN_MEM_NOT_CACHED=67108864,
    IMAGE_SCN_MEM_NOT_PAGED=134217728,
    IMAGE_SCN_MEM_SHARED=268435456,
    IMAGE_SCN_MEM_EXECUTE=536870912,
    IMAGE_SCN_MEM_READ=1073741824,
    IMAGE_SCN_MEM_WRITE=2147483648
} SectionFlags;

union Misc {
    dword PhysicalAddress;
    dword VirtualSize;
};

struct IMAGE_SECTION_HEADER {
    char Name[8];
    union Misc Misc;
    ImageBaseOffset32 VirtualAddress;
    dword SizeOfRawData;
    dword PointerToRawData;
    dword PointerToRelocations;
    dword PointerToLinenumbers;
    word NumberOfRelocations;
    word NumberOfLinenumbers;
    enum SectionFlags Characteristics;
};

typedef struct IMAGE_DEBUG_DIRECTORY IMAGE_DEBUG_DIRECTORY, *PIMAGE_DEBUG_DIRECTORY;

struct IMAGE_DEBUG_DIRECTORY {
    dword Characteristics;
    dword TimeDateStamp;
    word MajorVersion;
    word MinorVersion;
    dword Type;
    dword SizeOfData;
    dword AddressOfRawData;
    dword PointerToRawData;
};

typedef struct IMAGE_FILE_HEADER IMAGE_FILE_HEADER, *PIMAGE_FILE_HEADER;

struct IMAGE_FILE_HEADER {
    word Machine; /* 498 */
    word NumberOfSections;
    dword TimeDateStamp;
    dword PointerToSymbolTable;
    dword NumberOfSymbols;
    word SizeOfOptionalHeader;
    word Characteristics;
};

typedef struct IMAGE_NT_HEADERS32 IMAGE_NT_HEADERS32, *PIMAGE_NT_HEADERS32;

struct IMAGE_NT_HEADERS32 {
    char Signature[4];
    struct IMAGE_FILE_HEADER FileHeader;
    struct IMAGE_OPTIONAL_HEADER32 OptionalHeader;
};

typedef struct IMAGE_THUNK_DATA32 IMAGE_THUNK_DATA32, *PIMAGE_THUNK_DATA32;

struct IMAGE_THUNK_DATA32 {
    dword StartAddressOfRawData;
    dword EndAddressOfRawData;
    dword AddressOfIndex;
    dword AddressOfCallBacks;
    dword SizeOfZeroFill;
    dword Characteristics;
};

typedef struct _iobuf _iobuf, *P_iobuf;

struct _iobuf {
    char *_ptr;
    int _cnt;
    char *_base;
    int _flag;
    int _file;
    int _charbuf;
    int _bufsiz;
    char *_tmpfname;
};

typedef struct _iobuf FILE;

typedef void (*PMFN)(void *);

typedef struct _s_CatchableType _s_CatchableType, *P_s_CatchableType;

typedef struct TypeDescriptor TypeDescriptor, *PTypeDescriptor;

typedef struct PMD PMD, *PPMD;

typedef int ptrdiff_t;

struct PMD {
    ptrdiff_t mdisp;
    ptrdiff_t pdisp;
    ptrdiff_t vdisp;
};

struct _s_CatchableType {
    uint properties;
    struct TypeDescriptor *pType;
    struct PMD thisDisplacement;
    int sizeOrOffset;
    PMFN copyFunction;
};

struct TypeDescriptor {
    DWORD hash;
    void *spare;
    char name[0];
};

typedef struct _s_CatchableType CatchableType;

typedef struct _s_CatchableTypeArray _s_CatchableTypeArray, *P_s_CatchableTypeArray;

typedef struct _s_CatchableTypeArray CatchableTypeArray;

struct _s_CatchableTypeArray {
    int nCatchableTypes;
    CatchableType *arrayOfCatchableTypes[0];
};

typedef struct _s_ThrowInfo _s_ThrowInfo, *P_s_ThrowInfo;

typedef struct _s_ThrowInfo ThrowInfo;

struct _s_ThrowInfo {
    uint attributes;
    PMFN pmfnUnwind;
    int (*pForwardCompat)(void);
    CatchableTypeArray *pCatchableTypeArray;
};

typedef char *va_list;

typedef uint uintptr_t;

typedef ulong u_long;

typedef struct WSAData WSAData, *PWSAData;

typedef struct WSAData WSADATA;

struct WSAData {
    WORD wVersion;
    WORD wHighVersion;
    char szDescription[257];
    char szSystemStatus[129];
    ushort iMaxSockets;
    ushort iMaxUdpDg;
    char *lpVendorInfo;
};

typedef UINT_PTR SOCKET;

typedef ushort u_short;

typedef WSADATA *LPWSADATA;

typedef struct sockaddr sockaddr, *Psockaddr;

struct sockaddr {
    u_short sa_family;
    char sa_data[14];
};

typedef struct fd_set fd_set, *Pfd_set;

typedef uint u_int;

struct fd_set {
    u_int fd_count;
    SOCKET fd_array[64];
};

typedef struct timeval timeval, *Ptimeval;

struct timeval {
    long tv_sec;
    long tv_usec;
};

typedef struct _tiddata _tiddata, *P_tiddata;

typedef struct _tiddata *_ptiddata;

typedef struct threadmbcinfostruct threadmbcinfostruct, *Pthreadmbcinfostruct;

typedef struct threadmbcinfostruct *pthreadmbcinfo;

typedef struct threadlocaleinfostruct threadlocaleinfostruct, *Pthreadlocaleinfostruct;

typedef struct threadlocaleinfostruct *pthreadlocinfo;

typedef struct setloc_struct setloc_struct, *Psetloc_struct;

typedef struct setloc_struct _setloc_struct;

typedef struct localerefcount localerefcount, *Plocalerefcount;

typedef struct localerefcount locrefcount;

typedef struct lconv lconv, *Plconv;

typedef struct __lc_time_data __lc_time_data, *P__lc_time_data;

typedef struct _is_ctype_compatible _is_ctype_compatible, *P_is_ctype_compatible;

struct lconv {
    char *decimal_point;
    char *thousands_sep;
    char *grouping;
    char *int_curr_symbol;
    char *currency_symbol;
    char *mon_decimal_point;
    char *mon_thousands_sep;
    char *mon_grouping;
    char *positive_sign;
    char *negative_sign;
    char int_frac_digits;
    char frac_digits;
    char p_cs_precedes;
    char p_sep_by_space;
    char n_cs_precedes;
    char n_sep_by_space;
    char p_sign_posn;
    char n_sign_posn;
    wchar_t *_W_decimal_point;
    wchar_t *_W_thousands_sep;
    wchar_t *_W_int_curr_symbol;
    wchar_t *_W_currency_symbol;
    wchar_t *_W_mon_decimal_point;
    wchar_t *_W_mon_thousands_sep;
    wchar_t *_W_positive_sign;
    wchar_t *_W_negative_sign;
};

struct _is_ctype_compatible {
    ulong id;
    int is_clike;
};

struct setloc_struct {
    wchar_t *pchLanguage;
    wchar_t *pchCountry;
    int iLocState;
    int iPrimaryLen;
    BOOL bAbbrevLanguage;
    BOOL bAbbrevCountry;
    UINT _cachecp;
    wchar_t _cachein[131];
    wchar_t _cacheout[131];
    struct _is_ctype_compatible _Loc_c[5];
    wchar_t _cacheLocaleName[85];
};

struct threadmbcinfostruct {
    int refcount;
    int mbcodepage;
    int ismbcodepage;
    ushort mbulinfo[6];
    uchar mbctype[257];
    uchar mbcasemap[256];
    wchar_t *mblocalename;
};

struct localerefcount {
    char *locale;
    wchar_t *wlocale;
    int *refcount;
    int *wrefcount;
};

struct threadlocaleinfostruct {
    int refcount;
    uint lc_codepage;
    uint lc_collate_cp;
    uint lc_time_cp;
    locrefcount lc_category[6];
    int lc_clike;
    int mb_cur_max;
    int *lconv_intl_refcount;
    int *lconv_num_refcount;
    int *lconv_mon_refcount;
    struct lconv *lconv;
    int *ctype1_refcount;
    ushort *ctype1;
    ushort *pctype;
    uchar *pclmap;
    uchar *pcumap;
    struct __lc_time_data *lc_time_curr;
    wchar_t *locale_name[6];
};

struct _tiddata {
    ulong _tid;
    uintptr_t _thandle;
    int _terrno;
    ulong _tdoserrno;
    uint _fpds;
    ulong _holdrand;
    char *_token;
    wchar_t *_wtoken;
    uchar *_mtoken;
    char *_errmsg;
    wchar_t *_werrmsg;
    char *_namebuf0;
    wchar_t *_wnamebuf0;
    char *_namebuf1;
    wchar_t *_wnamebuf1;
    char *_asctimebuf;
    wchar_t *_wasctimebuf;
    void *_gmtimebuf;
    char *_cvtbuf;
    uchar _con_ch_buf[5];
    ushort _ch_buf_used;
    void *_initaddr;
    void *_initarg;
    void *_pxcptacttab;
    void *_tpxcptinfoptrs;
    int _tfpecode;
    pthreadmbcinfo ptmbcinfo;
    pthreadlocinfo ptlocinfo;
    int _ownlocale;
    ulong _NLG_dwCode;
    void *_terminate;
    void *_unexpected;
    void *_translator;
    void *_purecall;
    void *_curexception;
    void *_curcontext;
    int _ProcessingThrow;
    void *_curexcspec;
    void *_pFrameInfoChain;
    _setloc_struct _setloc_data;
    void *_reserved1;
    void *_reserved2;
    void *_reserved3;
    void *_reserved4;
    void *_reserved5;
    int _cxxReThrow;
    ulong __initDomain;
    int _initapartment;
};

struct __lc_time_data {
    char *wday_abbr[7];
    char *wday[7];
    char *month_abbr[12];
    char *month[12];
    char *ampm[2];
    char *ww_sdatefmt;
    char *ww_ldatefmt;
    char *ww_timefmt;
    int ww_caltype;
    int refcount;
    wchar_t *_W_wday_abbr[7];
    wchar_t *_W_wday[7];
    wchar_t *_W_month_abbr[12];
    wchar_t *_W_month[12];
    wchar_t *_W_ampm[2];
    wchar_t *_W_ww_sdatefmt;
    wchar_t *_W_ww_ldatefmt;
    wchar_t *_W_ww_timefmt;
    wchar_t *_W_ww_locale_name;
};

typedef struct AIEventListener AIEventListener, *PAIEventListener;

struct AIEventListener { /* PlaceHolder Structure */
};

typedef struct cbrushside_t cbrushside_t, *Pcbrushside_t;

struct cbrushside_t { /* PlaceHolder Structure */
};

typedef struct GfxSaveScreenParam GfxSaveScreenParam, *PGfxSaveScreenParam;

struct GfxSaveScreenParam { /* PlaceHolder Structure */
};

typedef struct XSurfaceCollisionNode XSurfaceCollisionNode, *PXSurfaceCollisionNode;

struct XSurfaceCollisionNode { /* PlaceHolder Structure */
};

typedef struct half half, *Phalf;

struct half { /* PlaceHolder Structure */
};

typedef struct GfxSkyDynamicIntensity GfxSkyDynamicIntensity, *PGfxSkyDynamicIntensity;

struct GfxSkyDynamicIntensity { /* PlaceHolder Structure */
};

typedef struct FxElemSpawnSound FxElemSpawnSound, *PFxElemSpawnSound;

struct FxElemSpawnSound { /* PlaceHolder Structure */
};

typedef struct callbackInfo callbackInfo, *PcallbackInfo;

struct callbackInfo { /* PlaceHolder Structure */
};

typedef struct bdLeagueSubdivisionInfo bdLeagueSubdivisionInfo, *PbdLeagueSubdivisionInfo;

struct bdLeagueSubdivisionInfo { /* PlaceHolder Structure */
};

typedef struct XGlobals XGlobals, *PXGlobals;

struct XGlobals { /* PlaceHolder Structure */
};

typedef struct XBoneInfo XBoneInfo, *PXBoneInfo;

struct XBoneInfo { /* PlaceHolder Structure */
};

typedef union vec4_t vec4_t, *Pvec4_t;

union vec4_t {
};

typedef enum OffhandClass {
} OffhandClass;

typedef union GfxColor GfxColor, *PGfxColor;

union GfxColor {
};

typedef struct GfxLightImage GfxLightImage, *PGfxLightImage;

struct GfxLightImage { /* PlaceHolder Structure */
};

typedef struct scrVmGlob_t scrVmGlob_t, *PscrVmGlob_t;

struct scrVmGlob_t { /* PlaceHolder Structure */
};

typedef struct XDollBody XDollBody, *PXDollBody;

struct XDollBody { /* PlaceHolder Structure */
};

typedef struct NUIP_LUMINANCE_IMAGE_FRAME NUIP_LUMINANCE_IMAGE_FRAME, *PNUIP_LUMINANCE_IMAGE_FRAME;

struct NUIP_LUMINANCE_IMAGE_FRAME { /* PlaceHolder Structure */
};

typedef struct GfxSurface GfxSurface, *PGfxSurface;

struct GfxSurface { /* PlaceHolder Structure */
};

typedef struct CPointerList<XAUDIO2::CX2SourceVoice,16,4294967295,0> CPointerList<XAUDIO2::CX2SourceVoice,16,4294967295,0>, *PCPointerList<XAUDIO2::CX2SourceVoice,16,4294967295,0>;

struct CPointerList<XAUDIO2::CX2SourceVoice,16,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct XAUDIO2_FILTER_PARAMETERS XAUDIO2_FILTER_PARAMETERS, *PXAUDIO2_FILTER_PARAMETERS;

struct XAUDIO2_FILTER_PARAMETERS { /* PlaceHolder Structure */
};

typedef struct com_devhost_globals com_devhost_globals, *Pcom_devhost_globals;

struct com_devhost_globals { /* PlaceHolder Structure */
};

typedef struct heli_height_lock_patches_t heli_height_lock_patches_t, *Pheli_height_lock_patches_t;

struct heli_height_lock_patches_t { /* PlaceHolder Structure */
};

typedef struct SndCurve SndCurve, *PSndCurve;

struct SndCurve { /* PlaceHolder Structure */
};

typedef struct char4 char4, *Pchar4;

struct char4 { /* PlaceHolder Structure */
};

typedef union FxSpawnDef FxSpawnDef, *PFxSpawnDef;

union FxSpawnDef {
};

typedef struct GfxScaledPlacement GfxScaledPlacement, *PGfxScaledPlacement;

struct GfxScaledPlacement { /* PlaceHolder Structure */
};

typedef struct GfxModelRigidSurface GfxModelRigidSurface, *PGfxModelRigidSurface;

struct GfxModelRigidSurface { /* PlaceHolder Structure */
};

typedef struct GfxStaticModelLmapVertexInfo GfxStaticModelLmapVertexInfo, *PGfxStaticModelLmapVertexInfo;

struct GfxStaticModelLmapVertexInfo { /* PlaceHolder Structure */
};

typedef struct eventAccumulator eventAccumulator, *PeventAccumulator;

struct eventAccumulator { /* PlaceHolder Structure */
};

typedef struct DynEntityServer DynEntityServer, *PDynEntityServer;

struct DynEntityServer { /* PlaceHolder Structure */
};

typedef struct bdTwitterUserAttribute bdTwitterUserAttribute, *PbdTwitterUserAttribute;

struct bdTwitterUserAttribute { /* PlaceHolder Structure */
};

typedef struct FixedSizeAllocator<GlassShard> FixedSizeAllocator<GlassShard>, *PFixedSizeAllocator<GlassShard>;

struct FixedSizeAllocator<GlassShard> { /* PlaceHolder Structure */
};

typedef struct FxElem FxElem, *PFxElem;

struct FxElem { /* PlaceHolder Structure */
};

typedef struct GfxExposureVolume GfxExposureVolume, *PGfxExposureVolume;

struct GfxExposureVolume { /* PlaceHolder Structure */
};

typedef struct DynEntityPose DynEntityPose, *PDynEntityPose;

struct DynEntityPose { /* PlaceHolder Structure */
};

typedef struct GfxReflectionProbe GfxReflectionProbe, *PGfxReflectionProbe;

struct GfxReflectionProbe { /* PlaceHolder Structure */
};

typedef struct scrStringDebugGlob_t scrStringDebugGlob_t, *PscrStringDebugGlob_t;

struct scrStringDebugGlob_t { /* PlaceHolder Structure */
};

typedef struct pathnode_tree_t pathnode_tree_t, *Ppathnode_tree_t;

struct pathnode_tree_t { /* PlaceHolder Structure */
};

typedef struct MINIZPNGAllocData MINIZPNGAllocData, *PMINIZPNGAllocData;

struct MINIZPNGAllocData { /* PlaceHolder Structure */
};

typedef struct demoDefaultBookmark demoDefaultBookmark, *PdemoDefaultBookmark;

struct demoDefaultBookmark { /* PlaceHolder Structure */
};

typedef struct GfxShadowGeometry GfxShadowGeometry, *PGfxShadowGeometry;

struct GfxShadowGeometry { /* PlaceHolder Structure */
};

typedef enum LocalClientNum_t {
} LocalClientNum_t;

typedef struct scrAnimPub_t scrAnimPub_t, *PscrAnimPub_t;

struct scrAnimPub_t { /* PlaceHolder Structure */
};

typedef struct GlassShard GlassShard, *PGlassShard;

struct GlassShard { /* PlaceHolder Structure */
};

typedef struct LbColumnDef LbColumnDef, *PLbColumnDef;

struct LbColumnDef { /* PlaceHolder Structure */
};

typedef struct BulletFireParams BulletFireParams, *PBulletFireParams;

struct BulletFireParams { /* PlaceHolder Structure */
};

typedef struct SndPlayback SndPlayback, *PSndPlayback;

struct SndPlayback { /* PlaceHolder Structure */
};

typedef struct bdSequenceNumber bdSequenceNumber, *PbdSequenceNumber;

struct bdSequenceNumber { /* PlaceHolder Structure */
};

typedef struct FootstepFXTableDef FootstepFXTableDef, *PFootstepFXTableDef;

struct FootstepFXTableDef { /* PlaceHolder Structure */
};

typedef struct DestructibleStage DestructibleStage, *PDestructibleStage;

struct DestructibleStage { /* PlaceHolder Structure */
};

typedef struct MenuCell MenuCell, *PMenuCell;

struct MenuCell { /* PlaceHolder Structure */
};

typedef enum BindIndex_t {
} BindIndex_t;

typedef struct bdLobbyService bdLobbyService, *PbdLobbyService;

struct bdLobbyService { /* PlaceHolder Structure */
};

typedef struct bdArray<bdQoSRemoteAddr> bdArray<bdQoSRemoteAddr>, *PbdArray<bdQoSRemoteAddr>;

struct bdArray<bdQoSRemoteAddr> { /* PlaceHolder Structure */
};

typedef struct auto_rigid_body auto_rigid_body, *Pauto_rigid_body;

struct auto_rigid_body { /* PlaceHolder Structure */
};

typedef struct lua_State lua_State, *Plua_State;

struct lua_State { /* PlaceHolder Structure */
};

typedef struct Bounds Bounds, *PBounds;

struct Bounds { /* PlaceHolder Structure */
};

typedef struct XMVECTORU8 XMVECTORU8, *PXMVECTORU8;

struct XMVECTORU8 { /* PlaceHolder Structure */
};

typedef struct EmblemCategory EmblemCategory, *PEmblemCategory;

struct EmblemCategory { /* PlaceHolder Structure */
};

typedef struct ConsoleRegionGeographicalRegionLookup ConsoleRegionGeographicalRegionLookup, *PConsoleRegionGeographicalRegionLookup;

struct ConsoleRegionGeographicalRegionLookup { /* PlaceHolder Structure */
};

typedef struct XSurfaceVertexInfo XSurfaceVertexInfo, *PXSurfaceVertexInfo;

struct XSurfaceVertexInfo { /* PlaceHolder Structure */
};

typedef struct physics_system physics_system, *Pphysics_system;

struct physics_system { /* PlaceHolder Structure */
};

typedef struct cgZBarrier_s cgZBarrier_s, *PcgZBarrier_s;

struct cgZBarrier_s { /* PlaceHolder Structure */
};

typedef struct FxImpactTable FxImpactTable, *PFxImpactTable;

struct FxImpactTable { /* PlaceHolder Structure */
};

typedef struct WeaponAttachment WeaponAttachment, *PWeaponAttachment;

struct WeaponAttachment { /* PlaceHolder Structure */
};

typedef struct sd_decoder sd_decoder, *Psd_decoder;

struct sd_decoder { /* PlaceHolder Structure */
};

typedef struct CMemoryHelper CMemoryHelper, *PCMemoryHelper;

struct CMemoryHelper { /* PlaceHolder Structure */
};

typedef struct bdTaskByteBuffer bdTaskByteBuffer, *PbdTaskByteBuffer;

struct bdTaskByteBuffer { /* PlaceHolder Structure */
};

typedef union XAnimIndices XAnimIndices, *PXAnimIndices;

union XAnimIndices {
};

typedef struct bdKeyValuePair bdKeyValuePair, *PbdKeyValuePair;

struct bdKeyValuePair { /* PlaceHolder Structure */
};

typedef struct SndRvParams SndRvParams, *PSndRvParams;

struct SndRvParams { /* PlaceHolder Structure */
};

typedef struct flameDrips_t flameDrips_t, *PflameDrips_t;

struct flameDrips_t { /* PlaceHolder Structure */
};

typedef struct bgsClientFields_s bgsClientFields_s, *PbgsClientFields_s;

struct bgsClientFields_s { /* PlaceHolder Structure */
};

typedef enum weapFireType_t {
} weapFireType_t;

typedef struct objFileInfo_t objFileInfo_t, *PobjFileInfo_t;

struct objFileInfo_t { /* PlaceHolder Structure */
};

typedef struct SndSpeakerMap SndSpeakerMap, *PSndSpeakerMap;

struct SndSpeakerMap { /* PlaceHolder Structure */
};

typedef struct bdPooledStorage bdPooledStorage, *PbdPooledStorage;

struct bdPooledStorage { /* PlaceHolder Structure */
};

typedef struct GfxImageFilterPass GfxImageFilterPass, *PGfxImageFilterPass;

struct GfxImageFilterPass { /* PlaceHolder Structure */
};

typedef struct FxBeamInfo FxBeamInfo, *PFxBeamInfo;

struct FxBeamInfo { /* PlaceHolder Structure */
};

typedef struct GjkTraceGeom GjkTraceGeom, *PGjkTraceGeom;

struct GjkTraceGeom { /* PlaceHolder Structure */
};

typedef struct bdReference<bdConnection> bdReference<bdConnection>, *PbdReference<bdConnection>;

struct bdReference<bdConnection> { /* PlaceHolder Structure */
};

typedef struct GfxStaticModelDrawInst GfxStaticModelDrawInst, *PGfxStaticModelDrawInst;

struct GfxStaticModelDrawInst { /* PlaceHolder Structure */
};

typedef struct DObjAnimMat DObjAnimMat, *PDObjAnimMat;

struct DObjAnimMat { /* PlaceHolder Structure */
};

typedef struct streamInfo streamInfo, *PstreamInfo;

struct streamInfo { /* PlaceHolder Structure */
};

typedef struct FxElemMarkVisuals FxElemMarkVisuals, *PFxElemMarkVisuals;

struct FxElemMarkVisuals { /* PlaceHolder Structure */
};

typedef struct VisualRope VisualRope, *PVisualRope;

struct VisualRope { /* PlaceHolder Structure */
};

typedef struct GfxViewInfo GfxViewInfo, *PGfxViewInfo;

struct GfxViewInfo { /* PlaceHolder Structure */
};

typedef struct StringTableCell StringTableCell, *PStringTableCell;

struct StringTableCell { /* PlaceHolder Structure */
};

typedef struct jqQueue jqQueue, *PjqQueue;

struct jqQueue { /* PlaceHolder Structure */
};

typedef struct GPUTimerFrame GPUTimerFrame, *PGPUTimerFrame;

struct GPUTimerFrame { /* PlaceHolder Structure */
};

typedef union entryInternalData entryInternalData, *PentryInternalData;

union entryInternalData {
};

typedef struct FontIcon FontIcon, *PFontIcon;

struct FontIcon { /* PlaceHolder Structure */
};

typedef struct GfxCompressedLightGridCoeffs GfxCompressedLightGridCoeffs, *PGfxCompressedLightGridCoeffs;

struct GfxCompressedLightGridCoeffs { /* PlaceHolder Structure */
};

typedef struct CThreadBase CThreadBase, *PCThreadBase;

struct CThreadBase { /* PlaceHolder Structure */
};

typedef struct BotSearchInfo BotSearchInfo, *PBotSearchInfo;

struct BotSearchInfo { /* PlaceHolder Structure */
};

typedef struct snd_autosim snd_autosim, *Psnd_autosim;

struct snd_autosim { /* PlaceHolder Structure */
};

typedef struct GfxLightGridEntry GfxLightGridEntry, *PGfxLightGridEntry;

struct GfxLightGridEntry { /* PlaceHolder Structure */
};

typedef struct destructible_event_t destructible_event_t, *Pdestructible_event_t;

struct destructible_event_t { /* PlaceHolder Structure */
};

typedef struct GfxLightDef GfxLightDef, *PGfxLightDef;

struct GfxLightDef { /* PlaceHolder Structure */
};

typedef struct ILeapFilter ILeapFilter, *PILeapFilter;

struct ILeapFilter { /* PlaceHolder Structure */
};

typedef struct MenuList MenuList, *PMenuList;

struct MenuList { /* PlaceHolder Structure */
};

typedef struct SndDuck SndDuck, *PSndDuck;

struct SndDuck { /* PlaceHolder Structure */
};

typedef struct GraphFloat GraphFloat, *PGraphFloat;

struct GraphFloat { /* PlaceHolder Structure */
};

typedef struct _D3DCAPS9 _D3DCAPS9, *P_D3DCAPS9;

struct _D3DCAPS9 { /* PlaceHolder Structure */
};

typedef struct CustomSearchInfo_FindPath CustomSearchInfo_FindPath, *PCustomSearchInfo_FindPath;

struct CustomSearchInfo_FindPath { /* PlaceHolder Structure */
};

typedef struct SCROLLDATA_LINE SCROLLDATA_LINE, *PSCROLLDATA_LINE;

struct SCROLLDATA_LINE { /* PlaceHolder Structure */
};

typedef struct clientState_s clientState_s, *PclientState_s;

struct clientState_s { /* PlaceHolder Structure */
};

typedef struct bdReference<class_bdByteBuffer> bdReference<class_bdByteBuffer>, *PbdReference<class_bdByteBuffer>;

struct bdReference<class_bdByteBuffer> { /* PlaceHolder Structure */
};

typedef struct com_parse_mark_t com_parse_mark_t, *Pcom_parse_mark_t;

struct com_parse_mark_t { /* PlaceHolder Structure */
};

typedef struct LocalizeEntry LocalizeEntry, *PLocalizeEntry;

struct LocalizeEntry { /* PlaceHolder Structure */
};

typedef struct ddlHash_t ddlHash_t, *PddlHash_t;

struct ddlHash_t { /* PlaceHolder Structure */
};

typedef struct CMemoryBlock CMemoryBlock, *PCMemoryBlock;

struct CMemoryBlock { /* PlaceHolder Structure */
};

typedef struct bdTrulyRandomImpl bdTrulyRandomImpl, *PbdTrulyRandomImpl;

struct bdTrulyRandomImpl { /* PlaceHolder Structure */
};

typedef enum team_t {
} team_t;

typedef struct pulse_sum_contact_point pulse_sum_contact_point, *Ppulse_sum_contact_point;

struct pulse_sum_contact_point { /* PlaceHolder Structure */
};

typedef struct rope_t rope_t, *Prope_t;

struct rope_t { /* PlaceHolder Structure */
};

typedef struct SndDspMasterEqParam SndDspMasterEqParam, *PSndDspMasterEqParam;

struct SndDspMasterEqParam { /* PlaceHolder Structure */
};

typedef struct Material Material, *PMaterial;

struct Material { /* PlaceHolder Structure */
};

typedef struct flameGeneric_s flameGeneric_s, *PflameGeneric_s;

struct flameGeneric_s { /* PlaceHolder Structure */
};

typedef enum XMP_CLIENT {
} XMP_CLIENT;

typedef struct QUEUE_NODE QUEUE_NODE, *PQUEUE_NODE;

struct QUEUE_NODE { /* PlaceHolder Structure */
};

typedef struct ClientGameState ClientGameState, *PClientGameState;

struct ClientGameState { /* PlaceHolder Structure */
};

typedef struct bdTeamMember bdTeamMember, *PbdTeamMember;

struct bdTeamMember { /* PlaceHolder Structure */
};

typedef struct snd_weapon_shot snd_weapon_shot, *Psnd_weapon_shot;

struct snd_weapon_shot { /* PlaceHolder Structure */
};

typedef struct FxLiveUpdate FxLiveUpdate, *PFxLiveUpdate;

struct FxLiveUpdate { /* PlaceHolder Structure */
};

typedef struct _XSTUDIO_EVENT_DATA_IDENTITY _XSTUDIO_EVENT_DATA_IDENTITY, *P_XSTUDIO_EVENT_DATA_IDENTITY;

struct _XSTUDIO_EVENT_DATA_IDENTITY { /* PlaceHolder Structure */
};

typedef struct phys_assert_info phys_assert_info, *Pphys_assert_info;

struct phys_assert_info { /* PlaceHolder Structure */
};

typedef struct _ETX_DATA_FIELD _ETX_DATA_FIELD, *P_ETX_DATA_FIELD;

struct _ETX_DATA_FIELD { /* PlaceHolder Structure */
};

typedef struct DynEntityColl DynEntityColl, *PDynEntityColl;

struct DynEntityColl { /* PlaceHolder Structure */
};

typedef struct _D3DPRIVATE_SCALER_PARAMETERS _D3DPRIVATE_SCALER_PARAMETERS, *P_D3DPRIVATE_SCALER_PARAMETERS;

struct _D3DPRIVATE_SCALER_PARAMETERS { /* PlaceHolder Structure */
};

typedef struct sd_stream_globals sd_stream_globals, *Psd_stream_globals;

struct sd_stream_globals { /* PlaceHolder Structure */
};

typedef struct rpnStaticFunction_t rpnStaticFunction_t, *PrpnStaticFunction_t;

struct rpnStaticFunction_t { /* PlaceHolder Structure */
};

typedef struct jqBatchPool jqBatchPool, *PjqBatchPool;

struct jqBatchPool { /* PlaceHolder Structure */
};

typedef struct STIsland STIsland, *PSTIsland;

struct STIsland { /* PlaceHolder Structure */
};

typedef struct bdPendingBufferTransfer bdPendingBufferTransfer, *PbdPendingBufferTransfer;

struct bdPendingBufferTransfer { /* PlaceHolder Structure */
};

typedef struct Corona Corona, *PCorona;

struct Corona { /* PlaceHolder Structure */
};

typedef enum _ST_SKELETON_POSITION_TRACKING_STATE {
} _ST_SKELETON_POSITION_TRACKING_STATE;

typedef struct cgCloudLayer_t cgCloudLayer_t, *PcgCloudLayer_t;

struct cgCloudLayer_t { /* PlaceHolder Structure */
};

typedef struct NUIP_CAMERA_SYNC NUIP_CAMERA_SYNC, *PNUIP_CAMERA_SYNC;

struct NUIP_CAMERA_SYNC { /* PlaceHolder Structure */
};

typedef struct CgEntCollNode CgEntCollNode, *PCgEntCollNode;

struct CgEntCollNode { /* PlaceHolder Structure */
};

typedef struct GfxReflectionProbeVolumeData GfxReflectionProbeVolumeData, *PGfxReflectionProbeVolumeData;

struct GfxReflectionProbeVolumeData { /* PlaceHolder Structure */
};

typedef struct GfxViewport GfxViewport, *PGfxViewport;

struct GfxViewport { /* PlaceHolder Structure */
};

typedef struct DPFCONTEXT DPFCONTEXT, *PDPFCONTEXT;

struct DPFCONTEXT { /* PlaceHolder Structure */
};

typedef struct DynEntityDef DynEntityDef, *PDynEntityDef;

struct DynEntityDef { /* PlaceHolder Structure */
};

typedef struct sunflare_t sunflare_t, *Psunflare_t;

struct sunflare_t { /* PlaceHolder Structure */
};

typedef enum ClientNum_t {
} ClientNum_t;

typedef struct bdCypher3Des bdCypher3Des, *PbdCypher3Des;

struct bdCypher3Des { /* PlaceHolder Structure */
};

typedef struct flameSource_t flameSource_t, *PflameSource_t;

struct flameSource_t { /* PlaceHolder Structure */
};

typedef struct bdHTTPClient bdHTTPClient, *PbdHTTPClient;

struct bdHTTPClient { /* PlaceHolder Structure */
};

typedef struct BspSurfRegions BspSurfRegions, *PBspSurfRegions;

struct BspSurfRegions { /* PlaceHolder Structure */
};

typedef struct GfxDrawSurfListInfo GfxDrawSurfListInfo, *PGfxDrawSurfListInfo;

struct GfxDrawSurfListInfo { /* PlaceHolder Structure */
};

typedef struct ExpressionStatement ExpressionStatement, *PExpressionStatement;

struct ExpressionStatement { /* PlaceHolder Structure */
};

typedef struct GfxCell GfxCell, *PGfxCell;

struct GfxCell { /* PlaceHolder Structure */
};

typedef struct tsTeam_t tsTeam_t, *PtsTeam_t;

struct tsTeam_t { /* PlaceHolder Structure */
};

typedef struct FxElemDef FxElemDef, *PFxElemDef;

struct FxElemDef { /* PlaceHolder Structure */
};

typedef struct PhysGeomList PhysGeomList, *PPhysGeomList;

struct PhysGeomList { /* PlaceHolder Structure */
};

typedef enum keyNum_t {
} keyNum_t;

typedef struct broad_phase_base broad_phase_base, *Pbroad_phase_base;

struct broad_phase_base { /* PlaceHolder Structure */
};

typedef struct XAnimFrameData XAnimFrameData, *PXAnimFrameData;

struct XAnimFrameData { /* PlaceHolder Structure */
};

typedef struct XAnimPartTransFrames XAnimPartTransFrames, *PXAnimPartTransFrames;

struct XAnimPartTransFrames { /* PlaceHolder Structure */
};

typedef struct tWAVEFORMATEX tWAVEFORMATEX, *PtWAVEFORMATEX;

struct tWAVEFORMATEX { /* PlaceHolder Structure */
};

typedef struct msg_t msg_t, *Pmsg_t;

struct msg_t { /* PlaceHolder Structure */
};

typedef struct pulse_sum_wheel pulse_sum_wheel, *Ppulse_sum_wheel;

struct pulse_sum_wheel { /* PlaceHolder Structure */
};

typedef struct bdReference<bdBitBuffer> bdReference<bdBitBuffer>, *PbdReference<bdBitBuffer>;

struct bdReference<bdBitBuffer> { /* PlaceHolder Structure */
};

typedef struct _NUIP_MOTION_FILTER_STATE _NUIP_MOTION_FILTER_STATE, *P_NUIP_MOTION_FILTER_STATE;

struct _NUIP_MOTION_FILTER_STATE { /* PlaceHolder Structure */
};

typedef struct gclient_t gclient_t, *Pgclient_t;

struct gclient_t { /* PlaceHolder Structure */
};

typedef struct rigid_body_constraint_wheel rigid_body_constraint_wheel, *Prigid_body_constraint_wheel;

struct rigid_body_constraint_wheel { /* PlaceHolder Structure */
};

typedef struct imageDef_s imageDef_s, *PimageDef_s;

struct imageDef_s { /* PlaceHolder Structure */
};

typedef struct short4 short4, *Pshort4;

struct short4 { /* PlaceHolder Structure */
};

typedef enum weapOverlayReticle_t {
} weapOverlayReticle_t;

typedef struct actor_fields_s actor_fields_s, *Pactor_fields_s;

struct actor_fields_s { /* PlaceHolder Structure */
};

typedef struct FxMarkPoint FxMarkPoint, *PFxMarkPoint;

struct FxMarkPoint { /* PlaceHolder Structure */
};

typedef struct textExp_s textExp_s, *PtextExp_s;

struct textExp_s { /* PlaceHolder Structure */
};

typedef struct bitarray<768> bitarray<768>, *Pbitarray<768>;

struct bitarray<768> { /* PlaceHolder Structure */
};

typedef struct GfxStaticModelInst GfxStaticModelInst, *PGfxStaticModelInst;

struct GfxStaticModelInst { /* PlaceHolder Structure */
};

typedef enum eAttachmentPoint {
} eAttachmentPoint;

typedef struct scrEvaluateGlob_t scrEvaluateGlob_t, *PscrEvaluateGlob_t;

struct scrEvaluateGlob_t { /* PlaceHolder Structure */
};

typedef struct textDef_s textDef_s, *PtextDef_s;

struct textDef_s { /* PlaceHolder Structure */
};

typedef struct phys_gjk_geom phys_gjk_geom, *Pphys_gjk_geom;

struct phys_gjk_geom { /* PlaceHolder Structure */
};

typedef struct XAnimDeltaPartQuatDataFrames2 XAnimDeltaPartQuatDataFrames2, *PXAnimDeltaPartQuatDataFrames2;

struct XAnimDeltaPartQuatDataFrames2 { /* PlaceHolder Structure */
};

typedef enum TractionType {
} TractionType;

typedef struct flameStream_s flameStream_s, *PflameStream_s;

struct flameStream_s { /* PlaceHolder Structure */
};

typedef struct FxPostLight FxPostLight, *PFxPostLight;

struct FxPostLight { /* PlaceHolder Structure */
};

typedef struct LeaderboardDef LeaderboardDef, *PLeaderboardDef;

struct LeaderboardDef { /* PlaceHolder Structure */
};

typedef struct FxSpriteInfo FxSpriteInfo, *PFxSpriteInfo;

struct FxSpriteInfo { /* PlaceHolder Structure */
};

typedef struct D3DDevice D3DDevice, *PD3DDevice;

struct D3DDevice { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<auto_rigid_body> phys_simple_allocator<auto_rigid_body>, *Pphys_simple_allocator<auto_rigid_body>;

struct phys_simple_allocator<auto_rigid_body> { /* PlaceHolder Structure */
};

typedef struct downloadStreamingInformation_t downloadStreamingInformation_t, *PdownloadStreamingInformation_t;

struct downloadStreamingInformation_t { /* PlaceHolder Structure */
};

typedef struct RagdollBody RagdollBody, *PRagdollBody;

struct RagdollBody { /* PlaceHolder Structure */
};

typedef struct EmblemSet EmblemSet, *PEmblemSet;

struct EmblemSet { /* PlaceHolder Structure */
};

typedef struct SessionData SessionData, *PSessionData;

struct SessionData { /* PlaceHolder Structure */
};

typedef struct SndPan SndPan, *PSndPan;

struct SndPan { /* PlaceHolder Structure */
};

typedef struct game_hudelem_s game_hudelem_s, *Pgame_hudelem_s;

struct game_hudelem_s { /* PlaceHolder Structure */
};

typedef struct KerningPairs KerningPairs, *PKerningPairs;

struct KerningPairs { /* PlaceHolder Structure */
};

typedef struct stream_fh stream_fh, *Pstream_fh;

struct stream_fh { /* PlaceHolder Structure */
};

typedef struct _USBD_XCAM_OBJECT _USBD_XCAM_OBJECT, *P_USBD_XCAM_OBJECT;

struct _USBD_XCAM_OBJECT { /* PlaceHolder Structure */
};

typedef struct CPointerList<XAUDIO2::CX2EffectChain::EffectEntry,1,4294967295,0> CPointerList<XAUDIO2::CX2EffectChain::EffectEntry,1,4294967295,0>, *PCPointerList<XAUDIO2::CX2EffectChain::EffectEntry,1,4294967295,0>;

struct CPointerList<XAUDIO2::CX2EffectChain::EffectEntry,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct DynEnt_FadeData DynEnt_FadeData, *PDynEnt_FadeData;

struct DynEnt_FadeData { /* PlaceHolder Structure */
};

typedef struct vehicle_node_t vehicle_node_t, *Pvehicle_node_t;

struct vehicle_node_t { /* PlaceHolder Structure */
};

typedef struct ClientPlayerWeaponInfo ClientPlayerWeaponInfo, *PClientPlayerWeaponInfo;

struct ClientPlayerWeaponInfo { /* PlaceHolder Structure */
};

typedef struct MaterialConstantDef MaterialConstantDef, *PMaterialConstantDef;

struct MaterialConstantDef { /* PlaceHolder Structure */
};

typedef struct MaterialTechnique MaterialTechnique, *PMaterialTechnique;

struct MaterialTechnique { /* PlaceHolder Structure */
};

typedef struct _NUICAM_IMAGE_STREAM_STATE _NUICAM_IMAGE_STREAM_STATE, *P_NUICAM_IMAGE_STREAM_STATE;

struct _NUICAM_IMAGE_STREAM_STATE { /* PlaceHolder Structure */
};

typedef struct Font_s Font_s, *PFont_s;

struct Font_s { /* PlaceHolder Structure */
};

typedef struct phys_mat44 phys_mat44, *Pphys_mat44;

struct phys_mat44 { /* PlaceHolder Structure */
};

typedef struct Glasses Glasses, *PGlasses;

struct Glasses { /* PlaceHolder Structure */
};

typedef struct Destructible Destructible, *PDestructible;

struct Destructible { /* PlaceHolder Structure */
};

typedef struct bdMutex bdMutex, *PbdMutex;

struct bdMutex { /* PlaceHolder Structure */
};

typedef struct actorState_s actorState_s, *PactorState_s;

struct actorState_s { /* PlaceHolder Structure */
};

typedef struct cgs_t cgs_t, *Pcgs_t;

struct cgs_t { /* PlaceHolder Structure */
};

typedef struct pulse_sum_constraint_solver pulse_sum_constraint_solver, *Ppulse_sum_constraint_solver;

struct pulse_sum_constraint_solver { /* PlaceHolder Structure */
};

typedef struct bdPagingToken bdPagingToken, *PbdPagingToken;

struct bdPagingToken { /* PlaceHolder Structure */
};

typedef struct SETJMP_VECTOR4 SETJMP_VECTOR4, *PSETJMP_VECTOR4;

struct SETJMP_VECTOR4 { /* PlaceHolder Structure */
};

typedef struct GfxLightRegion GfxLightRegion, *PGfxLightRegion;

struct GfxLightRegion { /* PlaceHolder Structure */
};

typedef struct visitor_base_t visitor_base_t, *Pvisitor_base_t;

struct visitor_base_t { /* PlaceHolder Structure */
};

typedef struct pulse_sum_normal pulse_sum_normal, *Ppulse_sum_normal;

struct pulse_sum_normal { /* PlaceHolder Structure */
};

typedef struct ColVert ColVert, *PColVert;

struct ColVert { /* PlaceHolder Structure */
};

typedef struct TempPackedOutline TempPackedOutline, *PTempPackedOutline;

struct TempPackedOutline { /* PlaceHolder Structure */
};

typedef union GPUFLOW_EXEC GPUFLOW_EXEC, *PGPUFLOW_EXEC;

union GPUFLOW_EXEC {
};

typedef struct EmblemLayer EmblemLayer, *PEmblemLayer;

struct EmblemLayer { /* PlaceHolder Structure */
};

typedef struct phys_static_array<flameGeneric_s*,1000> phys_static_array<flameGeneric_s*,1000>, *Pphys_static_array<flameGeneric_s*,1000>;

struct phys_static_array<flameGeneric_s*,1000> { /* PlaceHolder Structure */
};

typedef struct GfxVertex GfxVertex, *PGfxVertex;

struct GfxVertex { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<gjk_obb_t> phys_simple_allocator<gjk_obb_t>, *Pphys_simple_allocator<gjk_obb_t>;

struct phys_simple_allocator<gjk_obb_t> { /* PlaceHolder Structure */
};

typedef struct KeyValuePair KeyValuePair, *PKeyValuePair;

struct KeyValuePair { /* PlaceHolder Structure */
};

typedef struct XAPO_PROCESS_BUFFER_PARAMETERS XAPO_PROCESS_BUFFER_PARAMETERS, *PXAPO_PROCESS_BUFFER_PARAMETERS;

struct XAPO_PROCESS_BUFFER_PARAMETERS { /* PlaceHolder Structure */
};

typedef struct enumDvarDef_s enumDvarDef_s, *PenumDvarDef_s;

struct enumDvarDef_s { /* PlaceHolder Structure */
};

typedef struct GlassOutline GlassOutline, *PGlassOutline;

struct GlassOutline { /* PlaceHolder Structure */
};

typedef struct GamerPics GamerPics, *PGamerPics;

struct GamerPics { /* PlaceHolder Structure */
};

typedef struct bdEndpoint bdEndpoint, *PbdEndpoint;

struct bdEndpoint { /* PlaceHolder Structure */
};

typedef struct rectData_s rectData_s, *PrectData_s;

struct rectData_s { /* PlaceHolder Structure */
};

typedef struct bdNetImpl bdNetImpl, *PbdNetImpl;

struct bdNetImpl { /* PlaceHolder Structure */
};

typedef struct SndOverlayInfo SndOverlayInfo, *PSndOverlayInfo;

struct SndOverlayInfo { /* PlaceHolder Structure */
};

typedef struct scr_const_t scr_const_t, *Pscr_const_t;

struct scr_const_t { /* PlaceHolder Structure */
};

typedef struct bdLobbyConnection bdLobbyConnection, *PbdLobbyConnection;

struct bdLobbyConnection { /* PlaceHolder Structure */
};

typedef struct CMemoryManagedUnknown CMemoryManagedUnknown, *PCMemoryManagedUnknown;

struct CMemoryManagedUnknown { /* PlaceHolder Structure */
};

typedef struct vehicle_custom_path_t vehicle_custom_path_t, *Pvehicle_custom_path_t;

struct vehicle_custom_path_t { /* PlaceHolder Structure */
};

typedef enum SndMenuCategory {
} SndMenuCategory;

typedef struct CMemoryPool CMemoryPool, *PCMemoryPool;

struct CMemoryPool { /* PlaceHolder Structure */
};

typedef enum PIXMeta {
} PIXMeta;

typedef struct phys_simple_allocator<gjk_partition_t> phys_simple_allocator<gjk_partition_t>, *Pphys_simple_allocator<gjk_partition_t>;

struct phys_simple_allocator<gjk_partition_t> { /* PlaceHolder Structure */
};

typedef struct CArgument CArgument, *PCArgument;

struct CArgument { /* PlaceHolder Structure */
};

typedef struct entityHandler_t entityHandler_t, *PentityHandler_t;

struct entityHandler_t { /* PlaceHolder Structure */
};

typedef struct BspSurfRegionSetupInfo BspSurfRegionSetupInfo, *PBspSurfRegionSetupInfo;

struct BspSurfRegionSetupInfo { /* PlaceHolder Structure */
};

typedef struct jqModule jqModule, *PjqModule;

struct jqModule { /* PlaceHolder Structure */
};

typedef struct bdFacebookFriend bdFacebookFriend, *PbdFacebookFriend;

struct bdFacebookFriend { /* PlaceHolder Structure */
};

typedef struct MemoryBlock MemoryBlock, *PMemoryBlock;

struct MemoryBlock { /* PlaceHolder Structure */
};

typedef struct LFMEM LFMEM, *PLFMEM;

struct LFMEM { /* PlaceHolder Structure */
};

typedef struct gump_info_t gump_info_t, *Pgump_info_t;

struct gump_info_t { /* PlaceHolder Structure */
};

typedef struct XAnimParts XAnimParts, *PXAnimParts;

struct XAnimParts { /* PlaceHolder Structure */
};

typedef struct GfxRenderTarget GfxRenderTarget, *PGfxRenderTarget;

struct GfxRenderTarget { /* PlaceHolder Structure */
};

typedef enum cgScoreboardSort_e {
} cgScoreboardSort_e;

typedef struct qosPayload_t qosPayload_t, *PqosPayload_t;

struct qosPayload_t { /* PlaceHolder Structure */
};

typedef struct FxElemVelStateInFrame FxElemVelStateInFrame, *PFxElemVelStateInFrame;

struct FxElemVelStateInFrame { /* PlaceHolder Structure */
};

typedef struct IXAPOParameters IXAPOParameters, *PIXAPOParameters;

struct IXAPOParameters { /* PlaceHolder Structure */
};

typedef struct ScreenPlacement ScreenPlacement, *PScreenPlacement;

struct ScreenPlacement { /* PlaceHolder Structure */
};

typedef struct bdCookie bdCookie, *PbdCookie;

struct bdCookie { /* PlaceHolder Structure */
};

typedef struct DObj DObj, *PDObj;

struct DObj { /* PlaceHolder Structure */
};

typedef struct CollisionAabbTree CollisionAabbTree, *PCollisionAabbTree;

struct CollisionAabbTree { /* PlaceHolder Structure */
};

typedef struct itemDef_s itemDef_s, *PitemDef_s;

struct itemDef_s { /* PlaceHolder Structure */
};

typedef union FxEffectDefRef FxEffectDefRef, *PFxEffectDefRef;

union FxEffectDefRef {
};

typedef struct D3DCubeTexture D3DCubeTexture, *PD3DCubeTexture;

struct D3DCubeTexture { /* PlaceHolder Structure */
};

typedef struct field_t field_t, *Pfield_t;

struct field_t { /* PlaceHolder Structure */
};

typedef struct SndAlias SndAlias, *PSndAlias;

struct SndAlias { /* PlaceHolder Structure */
};

typedef struct _XMFLOAT4 _XMFLOAT4, *P_XMFLOAT4;

struct _XMFLOAT4 { /* PlaceHolder Structure */
};

typedef struct _D3DRESOLVE_PARAMETERSEX _D3DRESOLVE_PARAMETERSEX, *P_D3DRESOLVE_PARAMETERSEX;

struct _D3DRESOLVE_PARAMETERSEX { /* PlaceHolder Structure */
};

typedef struct CCriticalSection CCriticalSection, *PCCriticalSection;

struct CCriticalSection { /* PlaceHolder Structure */
};

typedef struct bdChunk bdChunk, *PbdChunk;

struct bdChunk { /* PlaceHolder Structure */
};

typedef struct WeaponVariantDef WeaponVariantDef, *PWeaponVariantDef;

struct WeaponVariantDef { /* PlaceHolder Structure */
};

typedef struct GfxSceneDynBrush GfxSceneDynBrush, *PGfxSceneDynBrush;

struct GfxSceneDynBrush { /* PlaceHolder Structure */
};

typedef enum LbAggType {
} LbAggType;

typedef struct FxCamera FxCamera, *PFxCamera;

struct FxCamera { /* PlaceHolder Structure */
};

typedef struct TracerDef TracerDef, *PTracerDef;

struct TracerDef { /* PlaceHolder Structure */
};

typedef struct fileShareDownloadInterceptor fileShareDownloadInterceptor, *PfileShareDownloadInterceptor;

struct fileShareDownloadInterceptor { /* PlaceHolder Structure */
};

typedef struct FxFloatRange FxFloatRange, *PFxFloatRange;

struct FxFloatRange { /* PlaceHolder Structure */
};

typedef struct SndFutz SndFutz, *PSndFutz;

struct SndFutz { /* PlaceHolder Structure */
};

typedef struct FxCameraUpdate FxCameraUpdate, *PFxCameraUpdate;

struct FxCameraUpdate { /* PlaceHolder Structure */
};

typedef struct VariantWind VariantWind, *PVariantWind;

struct VariantWind { /* PlaceHolder Structure */
};

typedef struct D3DResource D3DResource, *PD3DResource;

struct D3DResource { /* PlaceHolder Structure */
};

typedef struct multiDef_s multiDef_s, *PmultiDef_s;

struct multiDef_s { /* PlaceHolder Structure */
};

typedef struct _NUI_SKELETON_DATA _NUI_SKELETON_DATA, *P_NUI_SKELETON_DATA;

struct _NUI_SKELETON_DATA { /* PlaceHolder Structure */
};

typedef enum _D3DBLOCKTYPE {
} _D3DBLOCKTYPE;

typedef struct ClientSnapshotData ClientSnapshotData, *PClientSnapshotData;

struct ClientSnapshotData { /* PlaceHolder Structure */
};

typedef struct flameTable flameTable, *PflameTable;

struct flameTable { /* PlaceHolder Structure */
};

typedef struct clientInfo_t clientInfo_t, *PclientInfo_t;

struct clientInfo_t { /* PlaceHolder Structure */
};

typedef struct SndPatch SndPatch, *PSndPatch;

struct SndPatch { /* PlaceHolder Structure */
};

typedef enum AttachPointType {
} AttachPointType;

typedef struct GfxWorldFog GfxWorldFog, *PGfxWorldFog;

struct GfxWorldFog { /* PlaceHolder Structure */
};

typedef struct Avoid Avoid, *PAvoid;

struct Avoid { /* PlaceHolder Structure */
};

typedef struct IXAudio2Voice IXAudio2Voice, *PIXAudio2Voice;

struct IXAudio2Voice { /* PlaceHolder Structure */
};

typedef struct bdTaskResultProcessor bdTaskResultProcessor, *PbdTaskResultProcessor;

struct bdTaskResultProcessor { /* PlaceHolder Structure */
};

typedef struct _XOVERLAPPED _XOVERLAPPED, *P_XOVERLAPPED;

struct _XOVERLAPPED { /* PlaceHolder Structure */
};

typedef struct FixedSizeAllocator<TempPackedOutline> FixedSizeAllocator<TempPackedOutline>, *PFixedSizeAllocator<TempPackedOutline>;

struct FixedSizeAllocator<TempPackedOutline> { /* PlaceHolder Structure */
};

typedef struct D3DTexture D3DTexture, *PD3DTexture;

struct D3DTexture { /* PlaceHolder Structure */
};

typedef struct GfxWorldDpvsStatic GfxWorldDpvsStatic, *PGfxWorldDpvsStatic;

struct GfxWorldDpvsStatic { /* PlaceHolder Structure */
};

typedef struct GfxWorldDpvsPlanes GfxWorldDpvsPlanes, *PGfxWorldDpvsPlanes;

struct GfxWorldDpvsPlanes { /* PlaceHolder Structure */
};

typedef struct bdAddrHandle bdAddrHandle, *PbdAddrHandle;

struct bdAddrHandle { /* PlaceHolder Structure */
};

typedef struct GlassesClient GlassesClient, *PGlassesClient;

struct GlassesClient { /* PlaceHolder Structure */
};

typedef struct TriggerModel TriggerModel, *PTriggerModel;

struct TriggerModel { /* PlaceHolder Structure */
};

typedef struct animParamsDef_t animParamsDef_t, *PanimParamsDef_t;

struct animParamsDef_t { /* PlaceHolder Structure */
};

typedef struct MaterialVertexShader MaterialVertexShader, *PMaterialVertexShader;

struct MaterialVertexShader { /* PlaceHolder Structure */
};

typedef struct NUIP_FRAME_OUTPUT_STATE NUIP_FRAME_OUTPUT_STATE, *PNUIP_FRAME_OUTPUT_STATE;

struct NUIP_FRAME_OUTPUT_STATE { /* PlaceHolder Structure */
};

typedef enum CompassType {
} CompassType;

typedef struct TaskRecord TaskRecord, *PTaskRecord;

struct TaskRecord { /* PlaceHolder Structure */
};

typedef struct GfxLightingSHQuantized GfxLightingSHQuantized, *PGfxLightingSHQuantized;

struct GfxLightingSHQuantized { /* PlaceHolder Structure */
};

typedef struct GfxCmdBuf GfxCmdBuf, *PGfxCmdBuf;

struct GfxCmdBuf { /* PlaceHolder Structure */
};

typedef struct TIMED_RADIUS_DAMAGE TIMED_RADIUS_DAMAGE, *PTIMED_RADIUS_DAMAGE;

struct TIMED_RADIUS_DAMAGE { /* PlaceHolder Structure */
};

typedef enum activeReticleType_t {
} activeReticleType_t;

typedef struct XModelLodInfo XModelLodInfo, *PXModelLodInfo;

struct XModelLodInfo { /* PlaceHolder Structure */
};

typedef struct dvar_t dvar_t, *Pdvar_t;

struct dvar_t { /* PlaceHolder Structure */
};

typedef enum NuipStreamObjectIndexValues {
} NuipStreamObjectIndexValues;

typedef enum weapAnimFiles_t {
} weapAnimFiles_t;

typedef struct netchan_t netchan_t, *Pnetchan_t;

struct netchan_t { /* PlaceHolder Structure */
};

typedef struct bdTwitchUserInfo bdTwitchUserInfo, *PbdTwitchUserInfo;

struct bdTwitchUserInfo { /* PlaceHolder Structure */
};

typedef struct _GUID _GUID, *P_GUID;

struct _GUID { /* PlaceHolder Structure */
};

typedef struct pathlink_s pathlink_s, *Ppathlink_s;

struct pathlink_s { /* PlaceHolder Structure */
};

typedef enum GfxLightType {
} GfxLightType;

typedef struct _UCODE_R500VSUCODE _UCODE_R500VSUCODE, *P_UCODE_R500VSUCODE;

struct _UCODE_R500VSUCODE { /* PlaceHolder Structure */
};

typedef enum SndAliasType {
} SndAliasType;

typedef struct _pendedBadPlace _pendedBadPlace, *P_pendedBadPlace;

struct _pendedBadPlace { /* PlaceHolder Structure */
};

typedef struct vehicle_pathpos_t vehicle_pathpos_t, *Pvehicle_pathpos_t;

struct vehicle_pathpos_t { /* PlaceHolder Structure */
};

typedef struct bdLinkedList<bdReference<bdDataChunk>_> bdLinkedList<bdReference<bdDataChunk>_>, *PbdLinkedList<bdReference<bdDataChunk>_>;

struct bdLinkedList<bdReference<bdDataChunk>_> { /* PlaceHolder Structure */
};

typedef struct r_global_permanent_t r_global_permanent_t, *Pr_global_permanent_t;

struct r_global_permanent_t { /* PlaceHolder Structure */
};

typedef struct jqAtomicQueue<struct_jqConditionalQueue*,32> jqAtomicQueue<struct_jqConditionalQueue*,32>, *PjqAtomicQueue<struct_jqConditionalQueue*,32>;

struct jqAtomicQueue<struct_jqConditionalQueue*,32> { /* PlaceHolder Structure */
};

typedef struct CXLiveAsyncTaskInternal CXLiveAsyncTaskInternal, *PCXLiveAsyncTaskInternal;

struct CXLiveAsyncTaskInternal { /* PlaceHolder Structure */
};

typedef struct FxInt16Range FxInt16Range, *PFxInt16Range;

struct FxInt16Range { /* PlaceHolder Structure */
};

typedef struct FxElemVelStateSample FxElemVelStateSample, *PFxElemVelStateSample;

struct FxElemVelStateSample { /* PlaceHolder Structure */
};

typedef struct shellshock_parms_t shellshock_parms_t, *Pshellshock_parms_t;

struct shellshock_parms_t { /* PlaceHolder Structure */
};

typedef struct GenericEventScript GenericEventScript, *PGenericEventScript;

struct GenericEventScript { /* PlaceHolder Structure */
};

typedef struct ddlStructDef_t ddlStructDef_t, *PddlStructDef_t;

struct ddlStructDef_t { /* PlaceHolder Structure */
};

typedef struct clipMap_t clipMap_t, *PclipMap_t;

struct clipMap_t { /* PlaceHolder Structure */
};

typedef struct bgsAnim_s bgsAnim_s, *PbgsAnim_s;

struct bgsAnim_s { /* PlaceHolder Structure */
};

typedef enum GPUANISOFILTER {
} GPUANISOFILTER;

typedef enum expDataType {
} expDataType;

typedef struct XAUDIO2_EFFECT_CHAIN XAUDIO2_EFFECT_CHAIN, *PXAUDIO2_EFFECT_CHAIN;

struct XAUDIO2_EFFECT_CHAIN { /* PlaceHolder Structure */
};

typedef struct NUIP_STREAM_OBJECT NUIP_STREAM_OBJECT, *PNUIP_STREAM_OBJECT;

struct NUIP_STREAM_OBJECT { /* PlaceHolder Structure */
};

typedef struct Slug Slug, *PSlug;

struct Slug { /* PlaceHolder Structure */
};

typedef struct MaterialPass MaterialPass, *PMaterialPass;

struct MaterialPass { /* PlaceHolder Structure */
};

typedef struct UiContext UiContext, *PUiContext;

struct UiContext { /* PlaceHolder Structure */
};

typedef struct GfxAabbTree GfxAabbTree, *PGfxAabbTree;

struct GfxAabbTree { /* PlaceHolder Structure */
};

typedef struct phys_memory_manager phys_memory_manager, *Pphys_memory_manager;

struct phys_memory_manager { /* PlaceHolder Structure */
};

typedef struct bdYouTubeRegistrationResult bdYouTubeRegistrationResult, *PbdYouTubeRegistrationResult;

struct bdYouTubeRegistrationResult { /* PlaceHolder Structure */
};

typedef struct FootstepTableDef FootstepTableDef, *PFootstepTableDef;

struct FootstepTableDef { /* PlaceHolder Structure */
};

typedef struct StreamDelayInfo StreamDelayInfo, *PStreamDelayInfo;

struct StreamDelayInfo { /* PlaceHolder Structure */
};

typedef union LF_DATA LF_DATA, *PLF_DATA;

union LF_DATA {
};

typedef undefined ...;

typedef struct TempImage TempImage, *PTempImage;

struct TempImage { /* PlaceHolder Structure */
};

typedef struct SndContext SndContext, *PSndContext;

struct SndContext { /* PlaceHolder Structure */
};

typedef enum HksProfileUserEventType {
} HksProfileUserEventType;

typedef struct SaveGame SaveGame, *PSaveGame;

struct SaveGame { /* PlaceHolder Structure */
};

typedef struct bdSessionInvite bdSessionInvite, *PbdSessionInvite;

struct bdSessionInvite { /* PlaceHolder Structure */
};

typedef enum ImpactType {
} ImpactType;

typedef struct _NUI_IMAGE_FRAME _NUI_IMAGE_FRAME, *P_NUI_IMAGE_FRAME;

struct _NUI_IMAGE_FRAME { /* PlaceHolder Structure */
};

typedef struct XSurfaceCollisionTree XSurfaceCollisionTree, *PXSurfaceCollisionTree;

struct XSurfaceCollisionTree { /* PlaceHolder Structure */
};

typedef struct DynEntityClient DynEntityClient, *PDynEntityClient;

struct DynEntityClient { /* PlaceHolder Structure */
};

typedef struct _XINVITE_INFO _XINVITE_INFO, *P_XINVITE_INFO;

struct _XINVITE_INFO { /* PlaceHolder Structure */
};

typedef struct bdHTTPWrapperBase bdHTTPWrapperBase, *PbdHTTPWrapperBase;

struct bdHTTPWrapperBase { /* PlaceHolder Structure */
};

typedef struct localEntity_s localEntity_s, *PlocalEntity_s;

struct localEntity_s { /* PlaceHolder Structure */
};

typedef struct SndIndexEntry SndIndexEntry, *PSndIndexEntry;

struct SndIndexEntry { /* PlaceHolder Structure */
};

typedef struct flameFire_t flameFire_t, *PflameFire_t;

struct flameFire_t { /* PlaceHolder Structure */
};

typedef struct DestructiblePiece DestructiblePiece, *PDestructiblePiece;

struct DestructiblePiece { /* PlaceHolder Structure */
};

typedef struct ROMInfo ROMInfo, *PROMInfo;

struct ROMInfo { /* PlaceHolder Structure */
};

typedef struct GfxSceneDynModel GfxSceneDynModel, *PGfxSceneDynModel;

struct GfxSceneDynModel { /* PlaceHolder Structure */
};

typedef struct sd_decoder_init sd_decoder_init, *Psd_decoder_init;

struct sd_decoder_init { /* PlaceHolder Structure */
};

typedef struct SndDspBiquadState SndDspBiquadState, *PSndDspBiquadState;

struct SndDspBiquadState { /* PlaceHolder Structure */
};

typedef struct bdGenericLeagueID bdGenericLeagueID, *PbdGenericLeagueID;

struct bdGenericLeagueID { /* PlaceHolder Structure */
};

typedef struct __type_info_node __type_info_node, *P__type_info_node;

struct __type_info_node { /* PlaceHolder Structure */
};

typedef struct TextureList TextureList, *PTextureList;

struct TextureList { /* PlaceHolder Structure */
};

typedef struct demoHighlightReelInformationDefine demoHighlightReelInformationDefine, *PdemoHighlightReelInformationDefine;

struct demoHighlightReelInformationDefine { /* PlaceHolder Structure */
};

typedef struct clientUIActive_t clientUIActive_t, *PclientUIActive_t;

struct clientUIActive_t { /* PlaceHolder Structure */
};

typedef struct _XMA_CONTEXT_DATA _XMA_CONTEXT_DATA, *P_XMA_CONTEXT_DATA;

struct _XMA_CONTEXT_DATA { /* PlaceHolder Structure */
};

typedef struct ZBarrierBoard ZBarrierBoard, *PZBarrierBoard;

struct ZBarrierBoard { /* PlaceHolder Structure */
};

typedef struct scrVarPub_t scrVarPub_t, *PscrVarPub_t;

struct scrVarPub_t { /* PlaceHolder Structure */
};

typedef struct GfxWorldDpvsDynamic GfxWorldDpvsDynamic, *PGfxWorldDpvsDynamic;

struct GfxWorldDpvsDynamic { /* PlaceHolder Structure */
};

typedef struct PerfTimerFrameHistory PerfTimerFrameHistory, *PPerfTimerFrameHistory;

struct PerfTimerFrameHistory { /* PlaceHolder Structure */
};

typedef enum nodeType {
} nodeType;

typedef struct xenonUserData_t xenonUserData_t, *PxenonUserData_t;

struct xenonUserData_t { /* PlaceHolder Structure */
};

typedef struct SndSidechainDuck SndSidechainDuck, *PSndSidechainDuck;

struct SndSidechainDuck { /* PlaceHolder Structure */
};

typedef struct VehicleEngineSound VehicleEngineSound, *PVehicleEngineSound;

struct VehicleEngineSound { /* PlaceHolder Structure */
};

typedef union PackedLightingCoords PackedLightingCoords, *PPackedLightingCoords;

union PackedLightingCoords {
};

typedef struct CompassTurrets CompassTurrets, *PCompassTurrets;

struct CompassTurrets { /* PlaceHolder Structure */
};

typedef struct GfxWorldDraw GfxWorldDraw, *PGfxWorldDraw;

struct GfxWorldDraw { /* PlaceHolder Structure */
};

typedef struct function_stack_t function_stack_t, *Pfunction_stack_t;

struct function_stack_t { /* PlaceHolder Structure */
};

typedef struct ClipInfo ClipInfo, *PClipInfo;

struct ClipInfo { /* PlaceHolder Structure */
};

typedef struct GlassesServer GlassesServer, *PGlassesServer;

struct GlassesServer { /* PlaceHolder Structure */
};

typedef struct entityState_s entityState_s, *PentityState_s;

struct entityState_s { /* PlaceHolder Structure */
};

typedef struct FxSpawnEffectCmd FxSpawnEffectCmd, *PFxSpawnEffectCmd;

struct FxSpawnEffectCmd { /* PlaceHolder Structure */
};

typedef struct bdGroupCount bdGroupCount, *PbdGroupCount;

struct bdGroupCount { /* PlaceHolder Structure */
};

typedef struct MapTriggers MapTriggers, *PMapTriggers;

struct MapTriggers { /* PlaceHolder Structure */
};

typedef struct threat_bias_t threat_bias_t, *Pthreat_bias_t;

struct threat_bias_t { /* PlaceHolder Structure */
};

typedef struct matchScoreBoardData_t matchScoreBoardData_t, *PmatchScoreBoardData_t;

struct matchScoreBoardData_t { /* PlaceHolder Structure */
};

typedef struct BBBulletInfo BBBulletInfo, *PBBBulletInfo;

struct BBBulletInfo { /* PlaceHolder Structure */
};

typedef struct activeControllerIndexList activeControllerIndexList, *PactiveControllerIndexList;

struct activeControllerIndexList { /* PlaceHolder Structure */
};

typedef struct SndDriverGlobals SndDriverGlobals, *PSndDriverGlobals;

struct SndDriverGlobals { /* PlaceHolder Structure */
};

typedef union GfxDrawSurf GfxDrawSurf, *PGfxDrawSurf;

union GfxDrawSurf {
};

typedef struct GfxCmdBufContext GfxCmdBufContext, *PGfxCmdBufContext;

struct GfxCmdBufContext { /* PlaceHolder Structure */
};

typedef struct Picmip Picmip, *PPicmip;

struct Picmip { /* PlaceHolder Structure */
};

typedef struct bdStreamingTask bdStreamingTask, *PbdStreamingTask;

struct bdStreamingTask { /* PlaceHolder Structure */
};

typedef enum WeapAccuracyType {
} WeapAccuracyType;

typedef struct stype_t stype_t, *Pstype_t;

struct stype_t { /* PlaceHolder Structure */
};

typedef struct FixedSizeAllocator<GlassRenderer::FreeCmd> FixedSizeAllocator<GlassRenderer::FreeCmd>, *PFixedSizeAllocator<GlassRenderer::FreeCmd>;

struct FixedSizeAllocator<GlassRenderer::FreeCmd> { /* PlaceHolder Structure */
};

typedef struct bb_profilelog_t bb_profilelog_t, *Pbb_profilelog_t;

struct bb_profilelog_t { /* PlaceHolder Structure */
};

typedef struct bdCommonAddr bdCommonAddr, *PbdCommonAddr;

struct bdCommonAddr { /* PlaceHolder Structure */
};

typedef struct _STRING _STRING, *P_STRING;

struct _STRING { /* PlaceHolder Structure */
};

typedef struct _D3DPWLGAMMAENTRY _D3DPWLGAMMAENTRY, *P_D3DPWLGAMMAENTRY;

struct _D3DPWLGAMMAENTRY { /* PlaceHolder Structure */
};

typedef struct cached_tag_mat_t cached_tag_mat_t, *Pcached_tag_mat_t;

struct cached_tag_mat_t { /* PlaceHolder Structure */
};

typedef struct GfxHeroLight GfxHeroLight, *PGfxHeroLight;

struct GfxHeroLight { /* PlaceHolder Structure */
};

typedef struct FxInt8Range FxInt8Range, *PFxInt8Range;

struct FxInt8Range { /* PlaceHolder Structure */
};

typedef struct XBlock XBlock, *PXBlock;

struct XBlock { /* PlaceHolder Structure */
};

typedef struct bdLobbyConnectionListener bdLobbyConnectionListener, *PbdLobbyConnectionListener;

struct bdLobbyConnectionListener { /* PlaceHolder Structure */
};

typedef union MaterialArgumentDef MaterialArgumentDef, *PMaterialArgumentDef;

union MaterialArgumentDef {
};

typedef union PackedUnitVec PackedUnitVec, *PPackedUnitVec;

union PackedUnitVec {
};

typedef struct gjkcc_info_database_t gjkcc_info_database_t, *Pgjkcc_info_database_t;

struct gjkcc_info_database_t { /* PlaceHolder Structure */
};

typedef struct bdAntiCheatChallengeParam bdAntiCheatChallengeParam, *PbdAntiCheatChallengeParam;

struct bdAntiCheatChallengeParam { /* PlaceHolder Structure */
};

typedef struct IKJointVars IKJointVars, *PIKJointVars;

struct IKJointVars { /* PlaceHolder Structure */
};

typedef struct FontIconAlias FontIconAlias, *PFontIconAlias;

struct FontIconAlias { /* PlaceHolder Structure */
};

typedef struct XAnimPartTrans XAnimPartTrans, *PXAnimPartTrans;

struct XAnimPartTrans { /* PlaceHolder Structure */
};

typedef struct debug_patch_info_t debug_patch_info_t, *Pdebug_patch_info_t;

struct debug_patch_info_t { /* PlaceHolder Structure */
};

typedef struct Ui3dTextureWindow Ui3dTextureWindow, *PUi3dTextureWindow;

struct Ui3dTextureWindow { /* PlaceHolder Structure */
};

typedef enum MaterialVertexDeclType {
} MaterialVertexDeclType;

typedef struct CompassArtillery CompassArtillery, *PCompassArtillery;

struct CompassArtillery { /* PlaceHolder Structure */
};

typedef struct Machine Machine, *PMachine;

struct Machine { /* PlaceHolder Structure */
};

typedef struct SCROLLDATA SCROLLDATA, *PSCROLLDATA;

struct SCROLLDATA { /* PlaceHolder Structure */
};

typedef struct StreamFrontendGlob StreamFrontendGlob, *PStreamFrontendGlob;

struct StreamFrontendGlob { /* PlaceHolder Structure */
};

typedef struct bdLeagueSubdivisionHistoryResult bdLeagueSubdivisionHistoryResult, *PbdLeagueSubdivisionHistoryResult;

struct bdLeagueSubdivisionHistoryResult { /* PlaceHolder Structure */
};

typedef struct FxSpawnDefOneShot FxSpawnDefOneShot, *PFxSpawnDefOneShot;

struct FxSpawnDefOneShot { /* PlaceHolder Structure */
};

typedef struct CinematicGlob CinematicGlob, *PCinematicGlob;

struct CinematicGlob { /* PlaceHolder Structure */
};

typedef struct bdCookieAckChunk bdCookieAckChunk, *PbdCookieAckChunk;

struct bdCookieAckChunk { /* PlaceHolder Structure */
};

typedef enum PerfTimerDisplayType {
} PerfTimerDisplayType;

typedef struct _XSESSION_SEARCHRESULT_HEADER _XSESSION_SEARCHRESULT_HEADER, *P_XSESSION_SEARCHRESULT_HEADER;

struct _XSESSION_SEARCHRESULT_HEADER { /* PlaceHolder Structure */
};

typedef struct StickToCodeMap StickToCodeMap, *PStickToCodeMap;

struct StickToCodeMap { /* PlaceHolder Structure */
};

typedef union XAnimDynamicFrames XAnimDynamicFrames, *PXAnimDynamicFrames;

union XAnimDynamicFrames {
};

typedef struct ddlEnumDef_t ddlEnumDef_t, *PddlEnumDef_t;

struct ddlEnumDef_t { /* PlaceHolder Structure */
};

typedef struct D3DVolumeTexture D3DVolumeTexture, *PD3DVolumeTexture;

struct D3DVolumeTexture { /* PlaceHolder Structure */
};

typedef struct FxTrailDef FxTrailDef, *PFxTrailDef;

struct FxTrailDef { /* PlaceHolder Structure */
};

typedef struct MaterialTechniqueSet MaterialTechniqueSet, *PMaterialTechniqueSet;

struct MaterialTechniqueSet { /* PlaceHolder Structure */
};

typedef struct IUnknown IUnknown, *PIUnknown;

struct IUnknown { /* PlaceHolder Structure */
};

typedef struct GfxPackedVertexQuant GfxPackedVertexQuant, *PGfxPackedVertexQuant;

struct GfxPackedVertexQuant { /* PlaceHolder Structure */
};

typedef struct HunkUser HunkUser, *PHunkUser;

struct HunkUser { /* PlaceHolder Structure */
};

typedef struct SndAssetBankEntry SndAssetBankEntry, *PSndAssetBankEntry;

struct SndAssetBankEntry { /* PlaceHolder Structure */
};

typedef struct bdInitAckChunk bdInitAckChunk, *PbdInitAckChunk;

struct bdInitAckChunk { /* PlaceHolder Structure */
};

typedef struct playerState_s playerState_s, *PplayerState_s;

struct playerState_s { /* PlaceHolder Structure */
};

typedef struct phys_inplace_avl_tree<unsigned_int,generic_avl_map_node_t,generic_avl_map_node_t> phys_inplace_avl_tree<unsigned_int,generic_avl_map_node_t,generic_avl_map_node_t>, *Pphys_inplace_avl_tree<unsigned_int,generic_avl_map_node_t,generic_avl_map_node_t>;

struct phys_inplace_avl_tree<unsigned_int,generic_avl_map_node_t,generic_avl_map_node_t> { /* PlaceHolder Structure */
};

typedef struct D3DCommandBuffer D3DCommandBuffer, *PD3DCommandBuffer;

struct D3DCommandBuffer { /* PlaceHolder Structure */
};

typedef struct SessionCreateData SessionCreateData, *PSessionCreateData;

struct SessionCreateData { /* PlaceHolder Structure */
};

typedef struct UIAnimInfo UIAnimInfo, *PUIAnimInfo;

struct UIAnimInfo { /* PlaceHolder Structure */
};

typedef struct static_colgeom_visitor_t static_colgeom_visitor_t, *Pstatic_colgeom_visitor_t;

struct static_colgeom_visitor_t { /* PlaceHolder Structure */
};

typedef struct EmblemBGCategory EmblemBGCategory, *PEmblemBGCategory;

struct EmblemBGCategory { /* PlaceHolder Structure */
};

typedef struct mnode_t mnode_t, *Pmnode_t;

struct mnode_t { /* PlaceHolder Structure */
};

typedef struct bdContentStreaming bdContentStreaming, *PbdContentStreaming;

struct bdContentStreaming { /* PlaceHolder Structure */
};

typedef struct GfxBrushModel GfxBrushModel, *PGfxBrushModel;

struct GfxBrushModel { /* PlaceHolder Structure */
};

typedef struct SndSpeakerPair SndSpeakerPair, *PSndSpeakerPair;

struct SndSpeakerPair { /* PlaceHolder Structure */
};

typedef enum Bind_t {
} Bind_t;

typedef struct vehicle_physic_t vehicle_physic_t, *Pvehicle_physic_t;

struct vehicle_physic_t { /* PlaceHolder Structure */
};

typedef struct bdReference<bdTaskByteBuffer> bdReference<bdTaskByteBuffer>, *PbdReference<bdTaskByteBuffer>;

struct bdReference<bdTaskByteBuffer> { /* PlaceHolder Structure */
};

typedef struct Glass Glass, *PGlass;

struct Glass { /* PlaceHolder Structure */
};

typedef struct tlSystemCallbacks tlSystemCallbacks, *PtlSystemCallbacks;

struct tlSystemCallbacks { /* PlaceHolder Structure */
};

typedef struct scrAnimGlob_t scrAnimGlob_t, *PscrAnimGlob_t;

struct scrAnimGlob_t { /* PlaceHolder Structure */
};

typedef struct bdTwitterAccount bdTwitterAccount, *PbdTwitterAccount;

struct bdTwitterAccount { /* PlaceHolder Structure */
};

typedef struct bdDownloadInterceptor bdDownloadInterceptor, *PbdDownloadInterceptor;

struct bdDownloadInterceptor { /* PlaceHolder Structure */
};

typedef union XAnimPartTransData XAnimPartTransData, *PXAnimPartTransData;

union XAnimPartTransData {
};

typedef struct OverheadFade OverheadFade, *POverheadFade;

struct OverheadFade { /* PlaceHolder Structure */
};

typedef struct WeaponCamoMaterial WeaponCamoMaterial, *PWeaponCamoMaterial;

struct WeaponCamoMaterial { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<generic_avl_map_node_t> phys_simple_allocator<generic_avl_map_node_t>, *Pphys_simple_allocator<generic_avl_map_node_t>;

struct phys_simple_allocator<generic_avl_map_node_t> { /* PlaceHolder Structure */
};

typedef enum DBLOCK_READY {
} DBLOCK_READY;

typedef struct RendererDetails RendererDetails, *PRendererDetails;

struct RendererDetails { /* PlaceHolder Structure */
};

typedef struct tagInfo_t tagInfo_t, *PtagInfo_t;

struct tagInfo_t { /* PlaceHolder Structure */
};

typedef struct SndMaster SndMaster, *PSndMaster;

struct SndMaster { /* PlaceHolder Structure */
};

typedef struct LeaderboardRow<10> LeaderboardRow<10>, *PLeaderboardRow<10>;

struct LeaderboardRow<10> { /* PlaceHolder Structure */
};

typedef struct laser_cache_t laser_cache_t, *Plaser_cache_t;

struct laser_cache_t { /* PlaceHolder Structure */
};

typedef struct SSkinAnim SSkinAnim, *PSSkinAnim;

struct SSkinAnim { /* PlaceHolder Structure */
};

typedef struct bdLinkedList<bdSAckChunk::bdGapAckBlock> bdLinkedList<bdSAckChunk::bdGapAckBlock>, *PbdLinkedList<bdSAckChunk::bdGapAckBlock>;

struct bdLinkedList<bdSAckChunk::bdGapAckBlock> { /* PlaceHolder Structure */
};

typedef struct SSkinInstance SSkinInstance, *PSSkinInstance;

struct SSkinInstance { /* PlaceHolder Structure */
};

typedef struct GfxLightRegionAxis GfxLightRegionAxis, *PGfxLightRegionAxis;

struct GfxLightRegionAxis { /* PlaceHolder Structure */
};

typedef struct gentity_t gentity_t, *Pgentity_t;

struct gentity_t { /* PlaceHolder Structure */
};

typedef struct keyNumToNameMapping_t keyNumToNameMapping_t, *PkeyNumToNameMapping_t;

struct keyNumToNameMapping_t { /* PlaceHolder Structure */
};

typedef struct GfxLightmapArray GfxLightmapArray, *PGfxLightmapArray;

struct GfxLightmapArray { /* PlaceHolder Structure */
};

typedef struct GfxCompressedLightGridColors GfxCompressedLightGridColors, *PGfxCompressedLightGridColors;

struct GfxCompressedLightGridColors { /* PlaceHolder Structure */
};

typedef struct AnimScriptList AnimScriptList, *PAnimScriptList;

struct AnimScriptList { /* PlaceHolder Structure */
};

typedef union GPUTEXTURE_FETCH_CONSTANT GPUTEXTURE_FETCH_CONSTANT, *PGPUTEXTURE_FETCH_CONSTANT;

union GPUTEXTURE_FETCH_CONSTANT {
};

typedef struct vehicle_t vehicle_t, *Pvehicle_t;

struct vehicle_t { /* PlaceHolder Structure */
};

typedef struct scrVarDebugPub_t scrVarDebugPub_t, *PscrVarDebugPub_t;

struct scrVarDebugPub_t { /* PlaceHolder Structure */
};

typedef struct ILeap ILeap, *PILeap;

struct ILeap { /* PlaceHolder Structure */
};

typedef struct CmdArgs CmdArgs, *PCmdArgs;

struct CmdArgs { /* PlaceHolder Structure */
};

typedef struct GenericEventHandler GenericEventHandler, *PGenericEventHandler;

struct GenericEventHandler { /* PlaceHolder Structure */
};

typedef enum _XCAMCONFIGIDS {
} _XCAMCONFIGIDS;

typedef struct pointtrace_t pointtrace_t, *Ppointtrace_t;

struct pointtrace_t { /* PlaceHolder Structure */
};

typedef enum MaterialUpdateFrequency {
} MaterialUpdateFrequency;

typedef struct half4 half4, *Phalf4;

struct half4 { /* PlaceHolder Structure */
};

typedef struct cbrush_t cbrush_t, *Pcbrush_t;

struct cbrush_t { /* PlaceHolder Structure */
};

typedef struct float44 float44, *Pfloat44;

struct float44 { /* PlaceHolder Structure */
};

typedef struct gjk_geom_list_t gjk_geom_list_t, *Pgjk_geom_list_t;

struct gjk_geom_list_t { /* PlaceHolder Structure */
};

typedef struct lua_Debug lua_Debug, *Plua_Debug;

struct lua_Debug { /* PlaceHolder Structure */
};

typedef struct phys_gjk_cache_info phys_gjk_cache_info, *Pphys_gjk_cache_info;

struct phys_gjk_cache_info { /* PlaceHolder Structure */
};

typedef struct hksInstruction hksInstruction, *PhksInstruction;

struct hksInstruction { /* PlaceHolder Structure */
};

typedef struct imageBufferBlockInfo imageBufferBlockInfo, *PimageBufferBlockInfo;

struct imageBufferBlockInfo { /* PlaceHolder Structure */
};

typedef struct SndAliasList SndAliasList, *PSndAliasList;

struct SndAliasList { /* PlaceHolder Structure */
};

typedef struct BattleChatterParams BattleChatterParams, *PBattleChatterParams;

struct BattleChatterParams { /* PlaceHolder Structure */
};

typedef struct scr_animscript_t scr_animscript_t, *Pscr_animscript_t;

struct scr_animscript_t { /* PlaceHolder Structure */
};

typedef struct ShaderConstantSet ShaderConstantSet, *PShaderConstantSet;

struct ShaderConstantSet { /* PlaceHolder Structure */
};

typedef struct ComWorld ComWorld, *PComWorld;

struct ComWorld { /* PlaceHolder Structure */
};

typedef struct SndLoadedAssets SndLoadedAssets, *PSndLoadedAssets;

struct SndLoadedAssets { /* PlaceHolder Structure */
};

typedef struct GfxVolumePlane GfxVolumePlane, *PGfxVolumePlane;

struct GfxVolumePlane { /* PlaceHolder Structure */
};

typedef enum GfxPrimStatsCounters {
} GfxPrimStatsCounters;

typedef struct GfxCmdBufInput GfxCmdBufInput, *PGfxCmdBufInput;

struct GfxCmdBufInput { /* PlaceHolder Structure */
};

typedef struct EmblemIconType EmblemIconType, *PEmblemIconType;

struct EmblemIconType { /* PlaceHolder Structure */
};

typedef struct _XSESSION_INFO _XSESSION_INFO, *P_XSESSION_INFO;

struct _XSESSION_INFO { /* PlaceHolder Structure */
};

typedef enum _PixDataOpcodesType {
} _PixDataOpcodesType;

typedef struct _KEVENT _KEVENT, *P_KEVENT;

struct _KEVENT { /* PlaceHolder Structure */
};

typedef struct keyBoardUtitlity keyBoardUtitlity, *PkeyBoardUtitlity;

struct keyBoardUtitlity { /* PlaceHolder Structure */
};

typedef enum SndBus {
} SndBus;

typedef struct cLeaf_s cLeaf_s, *PcLeaf_s;

struct cLeaf_s { /* PlaceHolder Structure */
};

typedef struct phys_collision_pair phys_collision_pair, *Pphys_collision_pair;

struct phys_collision_pair { /* PlaceHolder Structure */
};

typedef struct PartyData_s PartyData_s, *PPartyData_s;

struct PartyData_s { /* PlaceHolder Structure */
};

typedef struct gameMsgDef_s gameMsgDef_s, *PgameMsgDef_s;

struct gameMsgDef_s { /* PlaceHolder Structure */
};

typedef struct DObjSkelMat DObjSkelMat, *PDObjSkelMat;

struct DObjSkelMat { /* PlaceHolder Structure */
};

typedef struct half2 half2, *Phalf2;

struct half2 { /* PlaceHolder Structure */
};

typedef struct scr_entref_t scr_entref_t, *Pscr_entref_t;

struct scr_entref_t { /* PlaceHolder Structure */
};

typedef enum PerfTimerDisplayMode {
} PerfTimerDisplayMode;

typedef struct CPointerList<XAUDIO2::CX2SubmixVoice,1,4294967295,0> CPointerList<XAUDIO2::CX2SubmixVoice,1,4294967295,0>, *PCPointerList<XAUDIO2::CX2SubmixVoice,1,4294967295,0>;

struct CPointerList<XAUDIO2::CX2SubmixVoice,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct contact_point_info contact_point_info, *Pcontact_point_info;

struct contact_point_info { /* PlaceHolder Structure */
};

typedef struct PathData PathData, *PPathData;

struct PathData { /* PlaceHolder Structure */
};

typedef struct VehicleAntenna VehicleAntenna, *PVehicleAntenna;

struct VehicleAntenna { /* PlaceHolder Structure */
};

typedef struct PartyField PartyField, *PPartyField;

struct PartyField { /* PlaceHolder Structure */
};

typedef struct bdDMLHierarchicalInfo bdDMLHierarchicalInfo, *PbdDMLHierarchicalInfo;

struct bdDMLHierarchicalInfo { /* PlaceHolder Structure */
};

typedef struct CinematicInfo CinematicInfo, *PCinematicInfo;

struct CinematicInfo { /* PlaceHolder Structure */
};

typedef struct CArgumentList CArgumentList, *PCArgumentList;

struct CArgumentList { /* PlaceHolder Structure */
};

typedef struct CPointerList<unsigned_int,1,4294967295,0> CPointerList<unsigned_int,1,4294967295,0>, *PCPointerList<unsigned_int,1,4294967295,0>;

struct CPointerList<unsigned_int,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct bdTimeStamp bdTimeStamp, *PbdTimeStamp;

struct bdTimeStamp { /* PlaceHolder Structure */
};

typedef struct GfxPortal GfxPortal, *PGfxPortal;

struct GfxPortal { /* PlaceHolder Structure */
};

typedef struct bdFacebookAccount bdFacebookAccount, *PbdFacebookAccount;

struct bdFacebookAccount { /* PlaceHolder Structure */
};

typedef struct menuDef_t menuDef_t, *PmenuDef_t;

struct menuDef_t { /* PlaceHolder Structure */
};

typedef struct EmblemBackground EmblemBackground, *PEmblemBackground;

struct EmblemBackground { /* PlaceHolder Structure */
};

typedef enum GfxPrimStatsStage {
} GfxPrimStatsStage;

typedef enum weapClipType_t {
} weapClipType_t;

typedef struct DxGlobals DxGlobals, *PDxGlobals;

struct DxGlobals { /* PlaceHolder Structure */
};

typedef struct GfxScene GfxScene, *PGfxScene;

struct GfxScene { /* PlaceHolder Structure */
};

typedef enum _D3DFORMAT {
} _D3DFORMAT;

typedef struct GfxGlobals GfxGlobals, *PGfxGlobals;

struct GfxGlobals { /* PlaceHolder Structure */
};

typedef union Weapon Weapon, *PWeapon;

union Weapon {
};

typedef struct SSkinVert SSkinVert, *PSSkinVert;

struct SSkinVert { /* PlaceHolder Structure */
};

typedef struct cpose_t cpose_t, *Pcpose_t;

struct cpose_t { /* PlaceHolder Structure */
};

typedef struct _XSTUDIO_IDENTITY_PRIVATE_INDEX_DATA _XSTUDIO_IDENTITY_PRIVATE_INDEX_DATA, *P_XSTUDIO_IDENTITY_PRIVATE_INDEX_DATA;

struct _XSTUDIO_IDENTITY_PRIVATE_INDEX_DATA { /* PlaceHolder Structure */
};

typedef struct columnInfo_s columnInfo_s, *PcolumnInfo_s;

struct columnInfo_s { /* PlaceHolder Structure */
};

typedef struct CMemoryBucket CMemoryBucket, *PCMemoryBucket;

struct CMemoryBucket { /* PlaceHolder Structure */
};

typedef struct SndBankGlobals SndBankGlobals, *PSndBankGlobals;

struct SndBankGlobals { /* PlaceHolder Structure */
};

typedef struct PlayerKeyState PlayerKeyState, *PPlayerKeyState;

struct PlayerKeyState { /* PlaceHolder Structure */
};

typedef struct _UCODE_R500PSUCODE _UCODE_R500PSUCODE, *P_UCODE_R500PSUCODE;

struct _UCODE_R500PSUCODE { /* PlaceHolder Structure */
};

typedef struct FontIconName FontIconName, *PFontIconName;

struct FontIconName { /* PlaceHolder Structure */
};

typedef struct GfxShadowMapVolume GfxShadowMapVolume, *PGfxShadowMapVolume;

struct GfxShadowMapVolume { /* PlaceHolder Structure */
};

typedef enum GfxPrimStatsTarget {
} GfxPrimStatsTarget;

typedef enum HksBytecodeStrippingLevel {
} HksBytecodeStrippingLevel;

typedef struct gjkcc_info gjkcc_info, *Pgjkcc_info;

struct gjkcc_info { /* PlaceHolder Structure */
};

typedef struct CNonBlockingQueue<ILeapFilter*> CNonBlockingQueue<ILeapFilter*>, *PCNonBlockingQueue<ILeapFilter*>;

struct CNonBlockingQueue<ILeapFilter*> { /* PlaceHolder Structure */
};

typedef struct bdLinkedList<bdPendingBufferTransfer> bdLinkedList<bdPendingBufferTransfer>, *PbdLinkedList<bdPendingBufferTransfer>;

struct bdLinkedList<bdPendingBufferTransfer> { /* PlaceHolder Structure */
};

typedef struct sysEvent_t sysEvent_t, *PsysEvent_t;

struct sysEvent_t { /* PlaceHolder Structure */
};

typedef union itemDefData_t itemDefData_t, *PitemDefData_t;

union itemDefData_t {
};

typedef enum FxUpdateEffectType {
} FxUpdateEffectType;

typedef union XAnimDeltaPartQuatData XAnimDeltaPartQuatData, *PXAnimDeltaPartQuatData;

union XAnimDeltaPartQuatData {
};

typedef struct GfxAssets GfxAssets, *PGfxAssets;

struct GfxAssets { /* PlaceHolder Structure */
};

typedef struct D3DLineTexture D3DLineTexture, *PD3DLineTexture;

struct D3DLineTexture { /* PlaceHolder Structure */
};

typedef struct MaterialTrace MaterialTrace, *PMaterialTrace;

struct MaterialTrace { /* PlaceHolder Structure */
};

typedef struct _ST_SKELETON_DATA _ST_SKELETON_DATA, *P_ST_SKELETON_DATA;

struct _ST_SKELETON_DATA { /* PlaceHolder Structure */
};

typedef struct XModelRigidCullInfoContext XModelRigidCullInfoContext, *PXModelRigidCullInfoContext;

struct XModelRigidCullInfoContext { /* PlaceHolder Structure */
};

typedef struct editFieldDef_s editFieldDef_s, *PeditFieldDef_s;

struct editFieldDef_s { /* PlaceHolder Structure */
};

typedef struct tlAtomicReadWriteMutex tlAtomicReadWriteMutex, *PtlAtomicReadWriteMutex;

struct tlAtomicReadWriteMutex { /* PlaceHolder Structure */
};

typedef struct listBoxDef_s listBoxDef_s, *PlistBoxDef_s;

struct listBoxDef_s { /* PlaceHolder Structure */
};

typedef struct FxSystem FxSystem, *PFxSystem;

struct FxSystem { /* PlaceHolder Structure */
};

typedef struct centity_t centity_t, *Pcentity_t;

struct centity_t { /* PlaceHolder Structure */
};

typedef struct ExtraCamDebugOrientation ExtraCamDebugOrientation, *PExtraCamDebugOrientation;

struct ExtraCamDebugOrientation { /* PlaceHolder Structure */
};

typedef struct FxTrailVertex FxTrailVertex, *PFxTrailVertex;

struct FxTrailVertex { /* PlaceHolder Structure */
};

typedef struct server_t server_t, *Pserver_t;

struct server_t { /* PlaceHolder Structure */
};

typedef union vec3_t vec3_t, *Pvec3_t;

union vec3_t {
};

typedef struct FxElemVisualState FxElemVisualState, *PFxElemVisualState;

struct FxElemVisualState { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<gjk_polygon_cylinder_t> phys_simple_allocator<gjk_polygon_cylinder_t>, *Pphys_simple_allocator<gjk_polygon_cylinder_t>;

struct phys_simple_allocator<gjk_polygon_cylinder_t> { /* PlaceHolder Structure */
};

typedef struct ShardGroup ShardGroup, *PShardGroup;

struct ShardGroup { /* PlaceHolder Structure */
};

typedef struct UrlMethod UrlMethod, *PUrlMethod;

struct UrlMethod { /* PlaceHolder Structure */
};

typedef struct FxSpatialFrame FxSpatialFrame, *PFxSpatialFrame;

struct FxSpatialFrame { /* PlaceHolder Structure */
};

typedef struct GfxStreamingAabbTree GfxStreamingAabbTree, *PGfxStreamingAabbTree;

struct GfxStreamingAabbTree { /* PlaceHolder Structure */
};

typedef enum eGameModes {
} eGameModes;

typedef struct ownerDrawDef_s ownerDrawDef_s, *PownerDrawDef_s;

struct ownerDrawDef_s { /* PlaceHolder Structure */
};

typedef struct QUEUE QUEUE, *PQUEUE;

struct QUEUE { /* PlaceHolder Structure */
};

typedef struct VehicleDef VehicleDef, *PVehicleDef;

struct VehicleDef { /* PlaceHolder Structure */
};

typedef struct profileMultiDef_s profileMultiDef_s, *PprofileMultiDef_s;

struct profileMultiDef_s { /* PlaceHolder Structure */
};

typedef union textDefData_t textDefData_t, *PtextDefData_t;

union textDefData_t {
};

typedef struct XModelCollSurf_s XModelCollSurf_s, *PXModelCollSurf_s;

struct XModelCollSurf_s { /* PlaceHolder Structure */
};

typedef struct IKState IKState, *PIKState;

struct IKState { /* PlaceHolder Structure */
};

typedef struct CPointerList<LEAPCORE::CBuffer,1,4294967295,0> CPointerList<LEAPCORE::CBuffer,1,4294967295,0>, *PCPointerList<LEAPCORE::CBuffer,1,4294967295,0>;

struct CPointerList<LEAPCORE::CBuffer,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct query_brush_model_gjk_geom_visitor query_brush_model_gjk_geom_visitor, *Pquery_brush_model_gjk_geom_visitor;

struct query_brush_model_gjk_geom_visitor { /* PlaceHolder Structure */
};

typedef struct CIN_CALLBACK_INFO CIN_CALLBACK_INFO, *PCIN_CALLBACK_INFO;

struct CIN_CALLBACK_INFO { /* PlaceHolder Structure */
};

typedef struct orientation_t orientation_t, *Porientation_t;

struct orientation_t { /* PlaceHolder Structure */
};

typedef struct bdLoopbackConnection bdLoopbackConnection, *PbdLoopbackConnection;

struct bdLoopbackConnection { /* PlaceHolder Structure */
};

typedef struct GfxPackedPlacement GfxPackedPlacement, *PGfxPackedPlacement;

struct GfxPackedPlacement { /* PlaceHolder Structure */
};

typedef struct bot_goal_t bot_goal_t, *Pbot_goal_t;

struct bot_goal_t { /* PlaceHolder Structure */
};

typedef struct CSchemaInMemory CSchemaInMemory, *PCSchemaInMemory;

struct CSchemaInMemory { /* PlaceHolder Structure */
};

typedef struct PhysConstraint PhysConstraint, *PPhysConstraint;

struct PhysConstraint { /* PlaceHolder Structure */
};

typedef struct GfxLight GfxLight, *PGfxLight;

struct GfxLight { /* PlaceHolder Structure */
};

typedef struct yuv420_render yuv420_render, *Pyuv420_render;

struct yuv420_render { /* PlaceHolder Structure */
};

typedef struct CSchemaAccess CSchemaAccess, *PCSchemaAccess;

struct CSchemaAccess { /* PlaceHolder Structure */
};

typedef struct AimAssistGlobals AimAssistGlobals, *PAimAssistGlobals;

struct AimAssistGlobals { /* PlaceHolder Structure */
};

typedef struct ddlState_t ddlState_t, *PddlState_t;

struct ddlState_t { /* PlaceHolder Structure */
};

typedef struct SndDuckGroup SndDuckGroup, *PSndDuckGroup;

struct SndDuckGroup { /* PlaceHolder Structure */
};

typedef struct _NUI_IMAGE_VIEW_AREA _NUI_IMAGE_VIEW_AREA, *P_NUI_IMAGE_VIEW_AREA;

struct _NUI_IMAGE_VIEW_AREA { /* PlaceHolder Structure */
};

typedef struct XAnimNotifyInfo XAnimNotifyInfo, *PXAnimNotifyInfo;

struct XAnimNotifyInfo { /* PlaceHolder Structure */
};

typedef enum scriptInstance_t {
} scriptInstance_t;

typedef struct GameWorldSp GameWorldSp, *PGameWorldSp;

struct GameWorldSp { /* PlaceHolder Structure */
};

typedef struct XModelPiece XModelPiece, *PXModelPiece;

struct XModelPiece { /* PlaceHolder Structure */
};

typedef struct GfxPixelShaderLoadDef GfxPixelShaderLoadDef, *PGfxPixelShaderLoadDef;

struct GfxPixelShaderLoadDef { /* PlaceHolder Structure */
};

typedef enum DynEntityDrawType {
} DynEntityDrawType;

typedef enum weapType_t {
} weapType_t;

typedef struct FxImpactEntry FxImpactEntry, *PFxImpactEntry;

struct FxImpactEntry { /* PlaceHolder Structure */
};

typedef struct PhysImpulse PhysImpulse, *PPhysImpulse;

struct PhysImpulse { /* PlaceHolder Structure */
};

typedef struct scrParserPub_t scrParserPub_t, *PscrParserPub_t;

struct scrParserPub_t { /* PlaceHolder Structure */
};

typedef struct bdVoteRankStatsInfo bdVoteRankStatsInfo, *PbdVoteRankStatsInfo;

struct bdVoteRankStatsInfo { /* PlaceHolder Structure */
};

typedef struct cStaticModel_s cStaticModel_s, *PcStaticModel_s;

struct cStaticModel_s { /* PlaceHolder Structure */
};

typedef struct GfxImage GfxImage, *PGfxImage;

struct GfxImage { /* PlaceHolder Structure */
};

typedef struct phys_free_list<NitrousVehicle> phys_free_list<NitrousVehicle>, *Pphys_free_list<NitrousVehicle>;

struct phys_free_list<NitrousVehicle> { /* PlaceHolder Structure */
};

typedef struct demoHighlightReelPreparingInformation demoHighlightReelPreparingInformation, *PdemoHighlightReelPreparingInformation;

struct demoHighlightReelPreparingInformation { /* PlaceHolder Structure */
};

typedef struct Occluder Occluder, *POccluder;

struct Occluder { /* PlaceHolder Structure */
};

typedef struct bdVerifyString bdVerifyString, *PbdVerifyString;

struct bdVerifyString { /* PlaceHolder Structure */
};

typedef struct XSurfaceSection XSurfaceSection, *PXSurfaceSection;

struct XSurfaceSection { /* PlaceHolder Structure */
};

typedef struct GfxStaticModelDrawStream GfxStaticModelDrawStream, *PGfxStaticModelDrawStream;

struct GfxStaticModelDrawStream { /* PlaceHolder Structure */
};

typedef enum weapInventoryType_t {
} weapInventoryType_t;

typedef union SndEntHandle SndEntHandle, *PSndEntHandle;

union SndEntHandle {
};

typedef struct _D3DVOLUME_DESC _D3DVOLUME_DESC, *P_D3DVOLUME_DESC;

struct _D3DVOLUME_DESC { /* PlaceHolder Structure */
};

typedef struct GfxWorldSun GfxWorldSun, *PGfxWorldSun;

struct GfxWorldSun { /* PlaceHolder Structure */
};

typedef struct _EX_TITLE_TERMINATE_REGISTRATION _EX_TITLE_TERMINATE_REGISTRATION, *P_EX_TITLE_TERMINATE_REGISTRATION;

struct _EX_TITLE_TERMINATE_REGISTRATION { /* PlaceHolder Structure */
};

typedef enum MipsterResult {
} MipsterResult;

typedef struct SndBank SndBank, *PSndBank;

struct SndBank { /* PlaceHolder Structure */
};

typedef enum weaponAltModel_t {
} weaponAltModel_t;

typedef struct broad_phase_memory broad_phase_memory, *Pbroad_phase_memory;

struct broad_phase_memory { /* PlaceHolder Structure */
};

typedef enum weapClass_t {
} weapClass_t;

typedef struct ScriptParseTree ScriptParseTree, *PScriptParseTree;

struct ScriptParseTree { /* PlaceHolder Structure */
};

typedef struct Ui3dStatus Ui3dStatus, *PUi3dStatus;

struct Ui3dStatus { /* PlaceHolder Structure */
};

typedef struct phys_convex_hull phys_convex_hull, *Pphys_convex_hull;

struct phys_convex_hull { /* PlaceHolder Structure */
};

typedef struct clientStatic_t clientStatic_t, *PclientStatic_t;

struct clientStatic_t { /* PlaceHolder Structure */
};

typedef struct _XCONTENT_CROSS_TITLE_DATA _XCONTENT_CROSS_TITLE_DATA, *P_XCONTENT_CROSS_TITLE_DATA;

struct _XCONTENT_CROSS_TITLE_DATA { /* PlaceHolder Structure */
};

typedef struct BufferAllocator BufferAllocator, *PBufferAllocator;

struct BufferAllocator { /* PlaceHolder Structure */
};

typedef struct FxSpotLightDef FxSpotLightDef, *PFxSpotLightDef;

struct FxSpotLightDef { /* PlaceHolder Structure */
};

typedef struct pathnode_tree_nodes_t pathnode_tree_nodes_t, *Ppathnode_tree_nodes_t;

struct pathnode_tree_nodes_t { /* PlaceHolder Structure */
};

typedef enum barrelType_t {
} barrelType_t;

typedef struct cmodel_t cmodel_t, *Pcmodel_t;

struct cmodel_t { /* PlaceHolder Structure */
};

typedef struct statAddValue_t statAddValue_t, *PstatAddValue_t;

struct statAddValue_t { /* PlaceHolder Structure */
};

typedef struct Operand Operand, *POperand;

struct Operand { /* PlaceHolder Structure */
};

typedef struct antilagActorStore_t antilagActorStore_t, *PantilagActorStore_t;

struct antilagActorStore_t { /* PlaceHolder Structure */
};

typedef struct jqWorker jqWorker, *PjqWorker;

struct jqWorker { /* PlaceHolder Structure */
};

typedef struct SSkinModel SSkinModel, *PSSkinModel;

struct SSkinModel { /* PlaceHolder Structure */
};

typedef enum _XCAMRESOLUTION {
} _XCAMRESOLUTION;

typedef struct StreamBlockIterator StreamBlockIterator, *PStreamBlockIterator;

struct StreamBlockIterator { /* PlaceHolder Structure */
};

typedef struct bdReference<bdCookie> bdReference<bdCookie>, *PbdReference<bdCookie>;

struct bdReference<bdCookie> { /* PlaceHolder Structure */
};

typedef struct GfxWorldFogModifierVolume GfxWorldFogModifierVolume, *PGfxWorldFogModifierVolume;

struct GfxWorldFogModifierVolume { /* PlaceHolder Structure */
};

typedef struct CURVESORTARGS CURVESORTARGS, *PCURVESORTARGS;

struct CURVESORTARGS { /* PlaceHolder Structure */
};

typedef struct Glyph Glyph, *PGlyph;

struct Glyph { /* PlaceHolder Structure */
};

typedef struct XAnimDeltaPartQuat XAnimDeltaPartQuat, *PXAnimDeltaPartQuat;

struct XAnimDeltaPartQuat { /* PlaceHolder Structure */
};

typedef union GPUFLOW_INSTRUCTION GPUFLOW_INSTRUCTION, *PGPUFLOW_INSTRUCTION;

union GPUFLOW_INSTRUCTION {
};

typedef enum IKBoneNames {
} IKBoneNames;

typedef struct CPointerList<XAUDIO2::CLeapBufferPool::NonStandardBufferSet,1,4294967295,0> CPointerList<XAUDIO2::CLeapBufferPool::NonStandardBufferSet,1,4294967295,0>, *PCPointerList<XAUDIO2::CLeapBufferPool::NonStandardBufferSet,1,4294967295,0>;

struct CPointerList<XAUDIO2::CLeapBufferPool::NonStandardBufferSet,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct GfxBackEndData GfxBackEndData, *PGfxBackEndData;

struct GfxBackEndData { /* PlaceHolder Structure */
};

typedef struct dmaterial_t dmaterial_t, *Pdmaterial_t;

struct dmaterial_t { /* PlaceHolder Structure */
};

typedef struct XAssetList XAssetList, *PXAssetList;

struct XAssetList { /* PlaceHolder Structure */
};

typedef struct WeaponCamoSet WeaponCamoSet, *PWeaponCamoSet;

struct WeaponCamoSet { /* PlaceHolder Structure */
};

typedef struct cCurve cCurve, *PcCurve;

struct cCurve { /* PlaceHolder Structure */
};

typedef struct DestructiblePose DestructiblePose, *PDestructiblePose;

struct DestructiblePose { /* PlaceHolder Structure */
};

typedef struct _D3DGAMMARAMP _D3DGAMMARAMP, *P_D3DGAMMARAMP;

struct _D3DGAMMARAMP { /* PlaceHolder Structure */
};

typedef struct PathFindInput PathFindInput, *PPathFindInput;

struct PathFindInput { /* PlaceHolder Structure */
};

typedef union statValue_t statValue_t, *PstatValue_t;

union statValue_t {
};

typedef struct FxGenerateVertsCmd FxGenerateVertsCmd, *PFxGenerateVertsCmd;

struct FxGenerateVertsCmd { /* PlaceHolder Structure */
};

typedef struct standard_query standard_query, *Pstandard_query;

struct standard_query { /* PlaceHolder Structure */
};

typedef struct WeaponAttachmentUnique WeaponAttachmentUnique, *PWeaponAttachmentUnique;

struct WeaponAttachmentUnique { /* PlaceHolder Structure */
};

typedef struct KeyValuePairs KeyValuePairs, *PKeyValuePairs;

struct KeyValuePairs { /* PlaceHolder Structure */
};

typedef struct CXAudio2VoiceCallback CXAudio2VoiceCallback, *PCXAudio2VoiceCallback;

struct CXAudio2VoiceCallback { /* PlaceHolder Structure */
};

typedef struct GfxWaterBuffer GfxWaterBuffer, *PGfxWaterBuffer;

struct GfxWaterBuffer { /* PlaceHolder Structure */
};

typedef struct phys_free_list<RagdollBody> phys_free_list<RagdollBody>, *Pphys_free_list<RagdollBody>;

struct phys_free_list<RagdollBody> { /* PlaceHolder Structure */
};

typedef struct pmove_t pmove_t, *Ppmove_t;

struct pmove_t { /* PlaceHolder Structure */
};

typedef struct LeapVoicePacket LeapVoicePacket, *PLeapVoicePacket;

struct LeapVoicePacket { /* PlaceHolder Structure */
};

typedef struct MaterialPixelShader MaterialPixelShader, *PMaterialPixelShader;

struct MaterialPixelShader { /* PlaceHolder Structure */
};

typedef struct LaunchData LaunchData, *PLaunchData;

struct LaunchData { /* PlaceHolder Structure */
};

typedef enum guidedMissileType_t {
} guidedMissileType_t;

typedef struct GfxCmdBufState GfxCmdBufState, *PGfxCmdBufState;

struct GfxCmdBufState { /* PlaceHolder Structure */
};

typedef struct zombieBoxWeapon_t zombieBoxWeapon_t, *PzombieBoxWeapon_t;

struct zombieBoxWeapon_t { /* PlaceHolder Structure */
};

typedef struct XModelPieces XModelPieces, *PXModelPieces;

struct XModelPieces { /* PlaceHolder Structure */
};

typedef struct dwUCDGetUserDetailsTask dwUCDGetUserDetailsTask, *PdwUCDGetUserDetailsTask;

struct dwUCDGetUserDetailsTask { /* PlaceHolder Structure */
};

typedef enum luiReturnCount_e {
} luiReturnCount_e;

typedef struct bdDataChunk bdDataChunk, *PbdDataChunk;

struct bdDataChunk { /* PlaceHolder Structure */
};

typedef struct GfxXModelDrawStream GfxXModelDrawStream, *PGfxXModelDrawStream;

struct GfxXModelDrawStream { /* PlaceHolder Structure */
};

typedef struct _D3DBOX _D3DBOX, *P_D3DBOX;

struct _D3DBOX { /* PlaceHolder Structure */
};

typedef struct bdRunnable bdRunnable, *PbdRunnable;

struct bdRunnable { /* PlaceHolder Structure */
};

typedef enum XAssetType {
} XAssetType;

typedef struct MaterialArgumentCodeConst MaterialArgumentCodeConst, *PMaterialArgumentCodeConst;

struct MaterialArgumentCodeConst { /* PlaceHolder Structure */
};

typedef struct vehicle_avoidnode_t vehicle_avoidnode_t, *Pvehicle_avoidnode_t;

struct vehicle_avoidnode_t { /* PlaceHolder Structure */
};

typedef struct GamePadCheat GamePadCheat, *PGamePadCheat;

struct GamePadCheat { /* PlaceHolder Structure */
};

typedef struct _ETX_PRODUCER _ETX_PRODUCER, *P_ETX_PRODUCER;

struct _ETX_PRODUCER { /* PlaceHolder Structure */
};

typedef struct PageHeap PageHeap, *PPageHeap;

struct PageHeap { /* PlaceHolder Structure */
};

typedef struct SndStartAliasInfo SndStartAliasInfo, *PSndStartAliasInfo;

struct SndStartAliasInfo { /* PlaceHolder Structure */
};

typedef struct collision_material_t collision_material_t, *Pcollision_material_t;

struct collision_material_t { /* PlaceHolder Structure */
};

typedef struct chull_t chull_t, *Pchull_t;

struct chull_t { /* PlaceHolder Structure */
};

typedef struct FxSmpDrawBuffer FxSmpDrawBuffer, *PFxSmpDrawBuffer;

struct FxSmpDrawBuffer { /* PlaceHolder Structure */
};

typedef struct _ETX_EVENT_DESCRIPTOR _ETX_EVENT_DESCRIPTOR, *P_ETX_EVENT_DESCRIPTOR;

struct _ETX_EVENT_DESCRIPTOR { /* PlaceHolder Structure */
};

typedef struct phys_gjk_input phys_gjk_input, *Pphys_gjk_input;

struct phys_gjk_input { /* PlaceHolder Structure */
};

typedef struct scrDebuggerGlob_t scrDebuggerGlob_t, *PscrDebuggerGlob_t;

struct scrDebuggerGlob_t { /* PlaceHolder Structure */
};

typedef struct ErrorMapEntryDetails ErrorMapEntryDetails, *PErrorMapEntryDetails;

struct ErrorMapEntryDetails { /* PlaceHolder Structure */
};

typedef struct RCinematicsBinkDuck RCinematicsBinkDuck, *PRCinematicsBinkDuck;

struct RCinematicsBinkDuck { /* PlaceHolder Structure */
};

typedef enum _D3DCOUNTER {
} _D3DCOUNTER;

typedef struct PhysConstraints PhysConstraints, *PPhysConstraints;

struct PhysConstraints { /* PlaceHolder Structure */
};

typedef struct GlassPackedOutline GlassPackedOutline, *PGlassPackedOutline;

struct GlassPackedOutline { /* PlaceHolder Structure */
};

typedef struct bdReference<bdChunk> bdReference<bdChunk>, *PbdReference<bdChunk>;

struct bdReference<bdChunk> { /* PlaceHolder Structure */
};

typedef struct GfxLightingSH GfxLightingSH, *PGfxLightingSH;

struct GfxLightingSH { /* PlaceHolder Structure */
};

typedef union focusDefData_t focusDefData_t, *PfocusDefData_t;

union focusDefData_t {
};

typedef struct ViewModelInfo ViewModelInfo, *PViewModelInfo;

struct ViewModelInfo { /* PlaceHolder Structure */
};

typedef struct GfxPlacement GfxPlacement, *PGfxPlacement;

struct GfxPlacement { /* PlaceHolder Structure */
};

typedef struct usercmd_s usercmd_s, *Pusercmd_s;

struct usercmd_s { /* PlaceHolder Structure */
};

typedef struct _NUICAM_CONTROL_REQUEST _NUICAM_CONTROL_REQUEST, *P_NUICAM_CONTROL_REQUEST;

struct _NUICAM_CONTROL_REQUEST { /* PlaceHolder Structure */
};

typedef struct GfxPosColorVertex GfxPosColorVertex, *PGfxPosColorVertex;

struct GfxPosColorVertex { /* PlaceHolder Structure */
};

typedef struct GfxExtraCamParms GfxExtraCamParms, *PGfxExtraCamParms;

struct GfxExtraCamParms { /* PlaceHolder Structure */
};

typedef enum weaponIconRatioType_t {
} weaponIconRatioType_t;

typedef union MaterialVertexStreamRouting MaterialVertexStreamRouting, *PMaterialVertexStreamRouting;

union MaterialVertexStreamRouting {
};

typedef struct CSchemaData CSchemaData, *PCSchemaData;

struct CSchemaData { /* PlaceHolder Structure */
};

typedef struct scrVmDebugPub_t scrVmDebugPub_t, *PscrVmDebugPub_t;

struct scrVmDebugPub_t { /* PlaceHolder Structure */
};

typedef struct expressionRpn expressionRpn, *PexpressionRpn;

struct expressionRpn { /* PlaceHolder Structure */
};

typedef struct notebonemap_t notebonemap_t, *Pnotebonemap_t;

struct notebonemap_t { /* PlaceHolder Structure */
};

typedef struct jqBatch jqBatch, *PjqBatch;

struct jqBatch { /* PlaceHolder Structure */
};

typedef struct huffman_t huffman_t, *Phuffman_t;

struct huffman_t { /* PlaceHolder Structure */
};

typedef struct traceWork_t traceWork_t, *PtraceWork_t;

struct traceWork_t { /* PlaceHolder Structure */
};

typedef enum turret_handler {
} turret_handler;

typedef struct bdHeartbeatAckChunk bdHeartbeatAckChunk, *PbdHeartbeatAckChunk;

struct bdHeartbeatAckChunk { /* PlaceHolder Structure */
};

typedef struct VehicleDriveBySound VehicleDriveBySound, *PVehicleDriveBySound;

struct VehicleDriveBySound { /* PlaceHolder Structure */
};

typedef struct SndDialogScriptIdLookup SndDialogScriptIdLookup, *PSndDialogScriptIdLookup;

struct SndDialogScriptIdLookup { /* PlaceHolder Structure */
};

typedef struct GfxMeshData GfxMeshData, *PGfxMeshData;

struct GfxMeshData { /* PlaceHolder Structure */
};

typedef struct ComPrimaryLight ComPrimaryLight, *PComPrimaryLight;

struct ComPrimaryLight { /* PlaceHolder Structure */
};

typedef enum ConstraintType {
} ConstraintType;

typedef struct DpvsGlob DpvsGlob, *PDpvsGlob;

struct DpvsGlob { /* PlaceHolder Structure */
};

typedef enum WeapStickinessType {
} WeapStickinessType;

typedef enum ai_animmode_t {
} ai_animmode_t;

typedef struct rigid_body rigid_body, *Prigid_body;

struct rigid_body { /* PlaceHolder Structure */
};

typedef struct scr_animtree_t scr_animtree_t, *Pscr_animtree_t;

struct scr_animtree_t { /* PlaceHolder Structure */
};

typedef struct SndDspVoiceFilterParam SndDspVoiceFilterParam, *PSndDspVoiceFilterParam;

struct SndDspVoiceFilterParam { /* PlaceHolder Structure */
};

typedef struct _XCONTENT_DATA _XCONTENT_DATA, *P_XCONTENT_DATA;

struct _XCONTENT_DATA { /* PlaceHolder Structure */
};

typedef struct bdPerformanceValue bdPerformanceValue, *PbdPerformanceValue;

struct bdPerformanceValue { /* PlaceHolder Structure */
};

typedef enum _NUIP_CAMERA_OWNER {
} _NUIP_CAMERA_OWNER;

typedef struct AimTarget_Cmd AimTarget_Cmd, *PAimTarget_Cmd;

struct AimTarget_Cmd { /* PlaceHolder Structure */
};

typedef struct SunFlareDynamic SunFlareDynamic, *PSunFlareDynamic;

struct SunFlareDynamic { /* PlaceHolder Structure */
};

typedef struct bdFileID bdFileID, *PbdFileID;

struct bdFileID { /* PlaceHolder Structure */
};

typedef struct RawFile RawFile, *PRawFile;

struct RawFile { /* PlaceHolder Structure */
};

typedef union XAnimDeltaPartQuatData2 XAnimDeltaPartQuatData2, *PXAnimDeltaPartQuatData2;

union XAnimDeltaPartQuatData2 {
};

typedef struct ClientPlayerAttachmentInfo ClientPlayerAttachmentInfo, *PClientPlayerAttachmentInfo;

struct ClientPlayerAttachmentInfo { /* PlaceHolder Structure */
};

typedef struct materialCommands_t materialCommands_t, *PmaterialCommands_t;

struct materialCommands_t { /* PlaceHolder Structure */
};

typedef struct bdUnicastConnection bdUnicastConnection, *PbdUnicastConnection;

struct bdUnicastConnection { /* PlaceHolder Structure */
};

typedef struct bdReference<bdMessage> bdReference<bdMessage>, *PbdReference<bdMessage>;

struct bdReference<bdMessage> { /* PlaceHolder Structure */
};

typedef struct FxIntRange FxIntRange, *PFxIntRange;

struct FxIntRange { /* PlaceHolder Structure */
};

typedef struct XModel XModel, *PXModel;

struct XModel { /* PlaceHolder Structure */
};

typedef struct D3DIndexBuffer D3DIndexBuffer, *PD3DIndexBuffer;

struct D3DIndexBuffer { /* PlaceHolder Structure */
};

typedef struct rectDef_s rectDef_s, *PrectDef_s;

struct rectDef_s { /* PlaceHolder Structure */
};

typedef enum WeapOverlayInteface_t {
} WeapOverlayInteface_t;

typedef struct MaterialTextureDef MaterialTextureDef, *PMaterialTextureDef;

struct MaterialTextureDef { /* PlaceHolder Structure */
};

typedef struct SlowMotionCommon SlowMotionCommon, *PSlowMotionCommon;

struct SlowMotionCommon { /* PlaceHolder Structure */
};

typedef struct bdBitBuffer bdBitBuffer, *PbdBitBuffer;

struct bdBitBuffer { /* PlaceHolder Structure */
};

typedef struct RedBlackCache RedBlackCache, *PRedBlackCache;

struct RedBlackCache { /* PlaceHolder Structure */
};

typedef struct XAnimDeltaPartQuat2 XAnimDeltaPartQuat2, *PXAnimDeltaPartQuat2;

struct XAnimDeltaPartQuat2 { /* PlaceHolder Structure */
};

typedef struct CPointerList<XAUDIO2_BUFFER,1,64,0> CPointerList<XAUDIO2_BUFFER,1,64,0>, *PCPointerList<XAUDIO2_BUFFER,1,64,0>;

struct CPointerList<XAUDIO2_BUFFER,1,64,0> { /* PlaceHolder Structure */
};

typedef union PackedTexCoords PackedTexCoords, *PPackedTexCoords;

union PackedTexCoords {
};

typedef union PackedLmapCoords PackedLmapCoords, *PPackedLmapCoords;

union PackedLmapCoords {
};

typedef struct PerfTimerStyle PerfTimerStyle, *PPerfTimerStyle;

struct PerfTimerStyle { /* PlaceHolder Structure */
};

typedef struct CompassActor CompassActor, *PCompassActor;

struct CompassActor { /* PlaceHolder Structure */
};

typedef struct bdUCDAccountStatus bdUCDAccountStatus, *PbdUCDAccountStatus;

struct bdUCDAccountStatus { /* PlaceHolder Structure */
};

typedef struct GameWorldMp GameWorldMp, *PGameWorldMp;

struct GameWorldMp { /* PlaceHolder Structure */
};

typedef struct DebugHelpConfiguration DebugHelpConfiguration, *PDebugHelpConfiguration;

struct DebugHelpConfiguration { /* PlaceHolder Structure */
};

typedef struct XSurfaceCollisionAabb XSurfaceCollisionAabb, *PXSurfaceCollisionAabb;

struct XSurfaceCollisionAabb { /* PlaceHolder Structure */
};

typedef enum WeapRotateType {
} WeapRotateType;

typedef struct CustomSearchInfo_FindPathClosestPossible CustomSearchInfo_FindPathClosestPossible, *PCustomSearchInfo_FindPathClosestPossible;

struct CustomSearchInfo_FindPathClosestPossible { /* PlaceHolder Structure */
};

typedef union FxElemExtendedDefPtr FxElemExtendedDefPtr, *PFxElemExtendedDefPtr;

union FxElemExtendedDefPtr {
};

typedef struct XAnimDeltaPart XAnimDeltaPart, *PXAnimDeltaPart;

struct XAnimDeltaPart { /* PlaceHolder Structure */
};

typedef struct WeaponCamo WeaponCamo, *PWeaponCamo;

struct WeaponCamo { /* PlaceHolder Structure */
};

typedef struct huff_t huff_t, *Phuff_t;

struct huff_t { /* PlaceHolder Structure */
};

typedef struct STInitParams STInitParams, *PSTInitParams;

struct STInitParams { /* PlaceHolder Structure */
};

typedef struct Qdb Qdb, *PQdb;

struct Qdb { /* PlaceHolder Structure */
};

typedef struct colgeom_debug_renderer_t colgeom_debug_renderer_t, *Pcolgeom_debug_renderer_t;

struct colgeom_debug_renderer_t { /* PlaceHolder Structure */
};

typedef struct StreamBackendGlob StreamBackendGlob, *PStreamBackendGlob;

struct StreamBackendGlob { /* PlaceHolder Structure */
};

typedef struct IXAudio2EngineCallback IXAudio2EngineCallback, *PIXAudio2EngineCallback;

struct IXAudio2EngineCallback { /* PlaceHolder Structure */
};

typedef struct MatchMakingInfo MatchMakingInfo, *PMatchMakingInfo;

struct MatchMakingInfo { /* PlaceHolder Structure */
};

typedef struct MipsterState MipsterState, *PMipsterState;

struct MipsterState { /* PlaceHolder Structure */
};

typedef enum MaterialWorldVertexFormat {
} MaterialWorldVertexFormat;

typedef struct IPakLoadedPackfile IPakLoadedPackfile, *PIPakLoadedPackfile;

struct IPakLoadedPackfile { /* PlaceHolder Structure */
};

typedef struct bot_t bot_t, *Pbot_t;

struct bot_t { /* PlaceHolder Structure */
};

typedef struct bdMatchMakingInfo bdMatchMakingInfo, *PbdMatchMakingInfo;

struct bdMatchMakingInfo { /* PlaceHolder Structure */
};

typedef struct actor_t actor_t, *Pactor_t;

struct actor_t { /* PlaceHolder Structure */
};

typedef struct EmblemIcon EmblemIcon, *PEmblemIcon;

struct EmblemIcon { /* PlaceHolder Structure */
};

typedef struct cscr_mp_data_t cscr_mp_data_t, *Pcscr_mp_data_t;

struct cscr_mp_data_t { /* PlaceHolder Structure */
};

typedef struct pathbasenode_t pathbasenode_t, *Ppathbasenode_t;

struct pathbasenode_t { /* PlaceHolder Structure */
};

typedef struct scr_anim_s scr_anim_s, *Pscr_anim_s;

struct scr_anim_s { /* PlaceHolder Structure */
};

typedef struct _XSTUDIO_IDENTITY_PUBLIC_INDEX_DATA _XSTUDIO_IDENTITY_PUBLIC_INDEX_DATA, *P_XSTUDIO_IDENTITY_PUBLIC_INDEX_DATA;

struct _XSTUDIO_IDENTITY_PUBLIC_INDEX_DATA { /* PlaceHolder Structure */
};

typedef enum ST_TRACKING_MODE {
} ST_TRACKING_MODE;

typedef enum weapPositionAnimNum_t {
} weapPositionAnimNum_t;

typedef struct bdReliableSendWindow bdReliableSendWindow, *PbdReliableSendWindow;

struct bdReliableSendWindow { /* PlaceHolder Structure */
};

typedef struct checkStopParams_t checkStopParams_t, *PcheckStopParams_t;

struct checkStopParams_t { /* PlaceHolder Structure */
};

typedef struct SCHEMA_UNION_INFO SCHEMA_UNION_INFO, *PSCHEMA_UNION_INFO;

struct SCHEMA_UNION_INFO { /* PlaceHolder Structure */
};

typedef struct XRigidVertList XRigidVertList, *PXRigidVertList;

struct XRigidVertList { /* PlaceHolder Structure */
};

typedef struct srfTriangles_t srfTriangles_t, *PsrfTriangles_t;

struct srfTriangles_t { /* PlaceHolder Structure */
};

typedef struct MaterialVertexDeclaration MaterialVertexDeclaration, *PMaterialVertexDeclaration;

struct MaterialVertexDeclaration { /* PlaceHolder Structure */
};

typedef struct GfxRenderTargetTexture GfxRenderTargetTexture, *PGfxRenderTargetTexture;

struct GfxRenderTargetTexture { /* PlaceHolder Structure */
};

typedef struct bdTaskResult bdTaskResult, *PbdTaskResult;

struct bdTaskResult { /* PlaceHolder Structure */
};

typedef struct _OBJECT_TYPE _OBJECT_TYPE, *P_OBJECT_TYPE;

struct _OBJECT_TYPE { /* PlaceHolder Structure */
};

typedef enum GPUCOLORFORMAT {
} GPUCOLORFORMAT;

typedef struct MenuRow MenuRow, *PMenuRow;

struct MenuRow { /* PlaceHolder Structure */
};

typedef struct bdDMLInfo bdDMLInfo, *PbdDMLInfo;

struct bdDMLInfo { /* PlaceHolder Structure */
};

typedef struct scr_classStruct_t scr_classStruct_t, *Pscr_classStruct_t;

struct scr_classStruct_t { /* PlaceHolder Structure */
};

typedef enum profile_setting {
} profile_setting;

typedef struct CustomSearchInfo_FindCloseNode CustomSearchInfo_FindCloseNode, *PCustomSearchInfo_FindCloseNode;

struct CustomSearchInfo_FindCloseNode { /* PlaceHolder Structure */
};

typedef struct CompassFakeFire CompassFakeFire, *PCompassFakeFire;

struct CompassFakeFire { /* PlaceHolder Structure */
};

typedef struct bdFeatureBanInfo bdFeatureBanInfo, *PbdFeatureBanInfo;

struct bdFeatureBanInfo { /* PlaceHolder Structure */
};

typedef struct DestructibleDef DestructibleDef, *PDestructibleDef;

struct DestructibleDef { /* PlaceHolder Structure */
};

typedef struct trace_t trace_t, *Ptrace_t;

struct trace_t { /* PlaceHolder Structure */
};

typedef struct PartyProber PartyProber, *PPartyProber;

struct PartyProber { /* PlaceHolder Structure */
};

typedef struct STPipelineProcessingState STPipelineProcessingState, *PSTPipelineProcessingState;

struct STPipelineProcessingState { /* PlaceHolder Structure */
};

typedef struct bdSingletonRegistryImpl bdSingletonRegistryImpl, *PbdSingletonRegistryImpl;

struct bdSingletonRegistryImpl { /* PlaceHolder Structure */
};

typedef struct _UCODE_HEADER _UCODE_HEADER, *P_UCODE_HEADER;

struct _UCODE_HEADER { /* PlaceHolder Structure */
};

typedef struct PhysObjUserData PhysObjUserData, *PPhysObjUserData;

struct PhysObjUserData { /* PlaceHolder Structure */
};

typedef struct CMarshaller CMarshaller, *PCMarshaller;

struct CMarshaller { /* PlaceHolder Structure */
};

typedef struct scrMemTreeGlob_t scrMemTreeGlob_t, *PscrMemTreeGlob_t;

struct scrMemTreeGlob_t { /* PlaceHolder Structure */
};

typedef struct CardMemory CardMemory, *PCardMemory;

struct CardMemory { /* PlaceHolder Structure */
};

typedef struct bdRemoteTaskManager bdRemoteTaskManager, *PbdRemoteTaskManager;

struct bdRemoteTaskManager { /* PlaceHolder Structure */
};

typedef struct r_backEndGlobals_t r_backEndGlobals_t, *Pr_backEndGlobals_t;

struct r_backEndGlobals_t { /* PlaceHolder Structure */
};

typedef struct XMVECTORF32 XMVECTORF32, *PXMVECTORF32;

struct XMVECTORF32 { /* PlaceHolder Structure */
};

typedef enum PenetrateType {
} PenetrateType;

typedef struct cLeafBrushNodeChildren_t cLeafBrushNodeChildren_t, *PcLeafBrushNodeChildren_t;

struct cLeafBrushNodeChildren_t { /* PlaceHolder Structure */
};

typedef struct IKSystem IKSystem, *PIKSystem;

struct IKSystem { /* PlaceHolder Structure */
};

typedef struct sharedUiInfo_t sharedUiInfo_t, *PsharedUiInfo_t;

struct sharedUiInfo_t { /* PlaceHolder Structure */
};

typedef struct team_move_other_context_t team_move_other_context_t, *Pteam_move_other_context_t;

struct team_move_other_context_t { /* PlaceHolder Structure */
};

typedef struct CinematicGlob_WebM CinematicGlob_WebM, *PCinematicGlob_WebM;

struct CinematicGlob_WebM { /* PlaceHolder Structure */
};

typedef struct flameRenderList_s flameRenderList_s, *PflameRenderList_s;

struct flameRenderList_s { /* PlaceHolder Structure */
};

typedef struct lagometer_t lagometer_t, *Plagometer_t;

struct lagometer_t { /* PlaceHolder Structure */
};

typedef struct DpvsDynamicCellCmd DpvsDynamicCellCmd, *PDpvsDynamicCellCmd;

struct DpvsDynamicCellCmd { /* PlaceHolder Structure */
};

typedef struct _PageHeap _PageHeap, *P_PageHeap;

struct _PageHeap { /* PlaceHolder Structure */
};

typedef struct StreamImageBlock StreamImageBlock, *PStreamImageBlock;

struct StreamImageBlock { /* PlaceHolder Structure */
};

typedef struct scoreInfo_t scoreInfo_t, *PscoreInfo_t;

struct scoreInfo_t { /* PlaceHolder Structure */
};

typedef struct bdSubscriptionInfo bdSubscriptionInfo, *PbdSubscriptionInfo;

struct bdSubscriptionInfo { /* PlaceHolder Structure */
};

typedef struct FxCmd FxCmd, *PFxCmd;

struct FxCmd { /* PlaceHolder Structure */
};

typedef struct GfxModelSkinnedSurface GfxModelSkinnedSurface, *PGfxModelSkinnedSurface;

struct GfxModelSkinnedSurface { /* PlaceHolder Structure */
};

typedef struct GfxWorldVertexData0 GfxWorldVertexData0, *PGfxWorldVertexData0;

struct GfxWorldVertexData0 { /* PlaceHolder Structure */
};

typedef struct GfxMeshGlobals GfxMeshGlobals, *PGfxMeshGlobals;

struct GfxMeshGlobals { /* PlaceHolder Structure */
};

typedef struct bdPreCopyResult bdPreCopyResult, *PbdPreCopyResult;

struct bdPreCopyResult { /* PlaceHolder Structure */
};

typedef struct RopeGenerateVertsCmd RopeGenerateVertsCmd, *PRopeGenerateVertsCmd;

struct RopeGenerateVertsCmd { /* PlaceHolder Structure */
};

typedef struct cachedSnapshot_t cachedSnapshot_t, *PcachedSnapshot_t;

struct cachedSnapshot_t { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<gjk_double_sphere_t> phys_simple_allocator<gjk_double_sphere_t>, *Pphys_simple_allocator<gjk_double_sphere_t>;

struct phys_simple_allocator<gjk_double_sphere_t> { /* PlaceHolder Structure */
};

typedef struct MemoryFile MemoryFile, *PMemoryFile;

struct MemoryFile { /* PlaceHolder Structure */
};

typedef struct TriggerSlab TriggerSlab, *PTriggerSlab;

struct TriggerSlab { /* PlaceHolder Structure */
};

typedef struct ai_animation_funcs_t ai_animation_funcs_t, *Pai_animation_funcs_t;

struct ai_animation_funcs_t { /* PlaceHolder Structure */
};

typedef struct cplane_s cplane_s, *Pcplane_s;

struct cplane_s { /* PlaceHolder Structure */
};

typedef struct snapshotProfileSystem_t snapshotProfileSystem_t, *PsnapshotProfileSystem_t;

struct snapshotProfileSystem_t { /* PlaceHolder Structure */
};

typedef struct GfxPackedVertex GfxPackedVertex, *PGfxPackedVertex;

struct GfxPackedVertex { /* PlaceHolder Structure */
};

typedef struct GfxFrameStats GfxFrameStats, *PGfxFrameStats;

struct GfxFrameStats { /* PlaceHolder Structure */
};

typedef struct CPointerList<XAUDIO2::CX2SourceVoiceXMA::CompletedXmaBuffer,1,4294967295,0> CPointerList<XAUDIO2::CX2SourceVoiceXMA::CompletedXmaBuffer,1,4294967295,0>, *PCPointerList<XAUDIO2::CX2SourceVoiceXMA::CompletedXmaBuffer,1,4294967295,0>;

struct CPointerList<XAUDIO2::CX2SourceVoiceXMA::CompletedXmaBuffer,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct MatchMakingQuery MatchMakingQuery, *PMatchMakingQuery;

struct MatchMakingQuery { /* PlaceHolder Structure */
};

typedef struct scrMemTreeDebugGlob_t scrMemTreeDebugGlob_t, *PscrMemTreeDebugGlob_t;

struct scrMemTreeDebugGlob_t { /* PlaceHolder Structure */
};

typedef struct bdReference<bdCommonAddr> bdReference<bdCommonAddr>, *PbdReference<bdCommonAddr>;

struct bdReference<bdCommonAddr> { /* PlaceHolder Structure */
};

typedef struct sentient_t sentient_t, *Psentient_t;

struct sentient_t { /* PlaceHolder Structure */
};

typedef struct bdPacket bdPacket, *PbdPacket;

struct bdPacket { /* PlaceHolder Structure */
};

typedef struct PlayerVehicleState PlayerVehicleState, *PPlayerVehicleState;

struct PlayerVehicleState { /* PlaceHolder Structure */
};

typedef struct SCRIPT_PENDING_BINUPDATE SCRIPT_PENDING_BINUPDATE, *PSCRIPT_PENDING_BINUPDATE;

struct SCRIPT_PENDING_BINUPDATE { /* PlaceHolder Structure */
};

typedef struct GfxLightCorona GfxLightCorona, *PGfxLightCorona;

struct GfxLightCorona { /* PlaceHolder Structure */
};

typedef enum bdSocketStatusCode {
} bdSocketStatusCode;

typedef union GPU_INTERPOLATORCONTROL GPU_INTERPOLATORCONTROL, *PGPU_INTERPOLATORCONTROL;

union GPU_INTERPOLATORCONTROL {
};

typedef struct GfxWorld GfxWorld, *PGfxWorld;

struct GfxWorld { /* PlaceHolder Structure */
};

typedef struct FontIconEntry FontIconEntry, *PFontIconEntry;

struct FontIconEntry { /* PlaceHolder Structure */
};

typedef enum ControllerIndex_t {
} ControllerIndex_t;

typedef struct bdReference<bdPendingBufferTransfer> bdReference<bdPendingBufferTransfer>, *PbdReference<bdPendingBufferTransfer>;

struct bdReference<bdPendingBufferTransfer> { /* PlaceHolder Structure */
};

typedef struct bgsClientFieldCallbacks_s bgsClientFieldCallbacks_s, *PbgsClientFieldCallbacks_s;

struct bgsClientFieldCallbacks_s { /* PlaceHolder Structure */
};

typedef struct SurfaceTypeSoundList SurfaceTypeSoundList, *PSurfaceTypeSoundList;

struct SurfaceTypeSoundList { /* PlaceHolder Structure */
};

typedef struct CXLiveAsyncTask CXLiveAsyncTask, *PCXLiveAsyncTask;

struct CXLiveAsyncTask { /* PlaceHolder Structure */
};

typedef struct CompassGuidedMissile CompassGuidedMissile, *PCompassGuidedMissile;

struct CompassGuidedMissile { /* PlaceHolder Structure */
};

typedef struct MaterialShaderArgument MaterialShaderArgument, *PMaterialShaderArgument;

struct MaterialShaderArgument { /* PlaceHolder Structure */
};

typedef struct SpuDmaBuffer SpuDmaBuffer, *PSpuDmaBuffer;

struct SpuDmaBuffer { /* PlaceHolder Structure */
};

typedef union operandInternalDataUnion operandInternalDataUnion, *PoperandInternalDataUnion;

union operandInternalDataUnion {
};

typedef struct SaveHeader SaveHeader, *PSaveHeader;

struct SaveHeader { /* PlaceHolder Structure */
};

typedef struct ddlMemberDef_t ddlMemberDef_t, *PddlMemberDef_t;

struct ddlMemberDef_t { /* PlaceHolder Structure */
};

typedef struct MatchmakingLogData MatchmakingLogData, *PMatchmakingLogData;

struct MatchmakingLogData { /* PlaceHolder Structure */
};

typedef struct bdYouTubeUserToken bdYouTubeUserToken, *PbdYouTubeUserToken;

struct bdYouTubeUserToken { /* PlaceHolder Structure */
};

typedef union XAnimDynamicIndices XAnimDynamicIndices, *PXAnimDynamicIndices;

union XAnimDynamicIndices {
};

typedef struct colgeom_visitor_inlined_t<300> colgeom_visitor_inlined_t<300>, *Pcolgeom_visitor_inlined_t<300>;

struct colgeom_visitor_inlined_t<300> { /* PlaceHolder Structure */
};

typedef struct CustomCodeConstantMapping CustomCodeConstantMapping, *PCustomCodeConstantMapping;

struct CustomCodeConstantMapping { /* PlaceHolder Structure */
};

typedef enum tracerType_t {
} tracerType_t;

typedef struct _NUI_HEAD_ORIENTATION_FRAME _NUI_HEAD_ORIENTATION_FRAME, *P_NUI_HEAD_ORIENTATION_FRAME;

struct _NUI_HEAD_ORIENTATION_FRAME { /* PlaceHolder Structure */
};

typedef struct CPartyLib CPartyLib, *PCPartyLib;

struct CPartyLib { /* PlaceHolder Structure */
};

typedef struct _ETX_COMPONENT_ID _ETX_COMPONENT_ID, *P_ETX_COMPONENT_ID;

struct _ETX_COMPONENT_ID { /* PlaceHolder Structure */
};

typedef struct bdAddr bdAddr, *PbdAddr;

struct bdAddr { /* PlaceHolder Structure */
};

typedef struct STHeadProposal STHeadProposal, *PSTHeadProposal;

struct STHeadProposal { /* PlaceHolder Structure */
};

typedef struct bdUCDAccountID bdUCDAccountID, *PbdUCDAccountID;

struct bdUCDAccountID { /* PlaceHolder Structure */
};

typedef struct HashEntry HashEntry, *PHashEntry;

struct HashEntry { /* PlaceHolder Structure */
};

typedef enum _XCAMFRAMERATE {
} _XCAMFRAMERATE;

typedef struct rigid_body_constraint_point rigid_body_constraint_point, *Prigid_body_constraint_point;

struct rigid_body_constraint_point { /* PlaceHolder Structure */
};

typedef struct SndRuntimeAssetBank SndRuntimeAssetBank, *PSndRuntimeAssetBank;

struct SndRuntimeAssetBank { /* PlaceHolder Structure */
};

typedef struct GfxModelSurfaceInfo GfxModelSurfaceInfo, *PGfxModelSurfaceInfo;

struct GfxModelSurfaceInfo { /* PlaceHolder Structure */
};

typedef struct complex_s complex_s, *Pcomplex_s;

struct complex_s { /* PlaceHolder Structure */
};

typedef struct _NUI_WAVE_STATE_PRIVATE _NUI_WAVE_STATE_PRIVATE, *P_NUI_WAVE_STATE_PRIVATE;

struct _NUI_WAVE_STATE_PRIVATE { /* PlaceHolder Structure */
};

typedef struct ShaderStats ShaderStats, *PShaderStats;

struct ShaderStats { /* PlaceHolder Structure */
};

typedef struct debugger_sval_s debugger_sval_s, *Pdebugger_sval_s;

struct debugger_sval_s { /* PlaceHolder Structure */
};

typedef struct FxEffectDef FxEffectDef, *PFxEffectDef;

struct FxEffectDef { /* PlaceHolder Structure */
};

typedef struct SndSpeakerConfig SndSpeakerConfig, *PSndSpeakerConfig;

struct SndSpeakerConfig { /* PlaceHolder Structure */
};

typedef enum weapStance_t {
} weapStance_t;

typedef struct GfxDrawMethod GfxDrawMethod, *PGfxDrawMethod;

struct GfxDrawMethod { /* PlaceHolder Structure */
};

typedef struct bdUserInfo bdUserInfo, *PbdUserInfo;

struct bdUserInfo { /* PlaceHolder Structure */
};

typedef enum UIContextIndex_t {
} UIContextIndex_t;

typedef struct WeaponCamoMaterialSet WeaponCamoMaterialSet, *PWeaponCamoMaterialSet;

struct WeaponCamoMaterialSet { /* PlaceHolder Structure */
};

typedef struct MarkInfo MarkInfo, *PMarkInfo;

struct MarkInfo { /* PlaceHolder Structure */
};

typedef struct XAnimDeltaPartQuatDataFrames XAnimDeltaPartQuatDataFrames, *PXAnimDeltaPartQuatDataFrames;

struct XAnimDeltaPartQuatDataFrames { /* PlaceHolder Structure */
};

typedef struct CG_PerfInfo CG_PerfInfo, *PCG_PerfInfo;

struct CG_PerfInfo { /* PlaceHolder Structure */
};

typedef struct ZBarrierDef ZBarrierDef, *PZBarrierDef;

struct ZBarrierDef { /* PlaceHolder Structure */
};

typedef struct bdArray<bdString> bdArray<bdString>, *PbdArray<bdString>;

struct bdArray<bdString> { /* PlaceHolder Structure */
};

typedef struct GfxImageFilter GfxImageFilter, *PGfxImageFilter;

struct GfxImageFilter { /* PlaceHolder Structure */
};

typedef struct ButtonToCodeMap_t ButtonToCodeMap_t, *PButtonToCodeMap_t;

struct ButtonToCodeMap_t { /* PlaceHolder Structure */
};

typedef struct cNode_t cNode_t, *PcNode_t;

struct cNode_t { /* PlaceHolder Structure */
};

typedef struct bdInitChunk bdInitChunk, *PbdInitChunk;

struct bdInitChunk { /* PlaceHolder Structure */
};

typedef struct actor_physics_t actor_physics_t, *Pactor_physics_t;

struct actor_physics_t { /* PlaceHolder Structure */
};

typedef struct CPointerList<LEAPCORE::Command,16,4294967295,4> CPointerList<LEAPCORE::Command,16,4294967295,4>, *PCPointerList<LEAPCORE::Command,16,4294967295,4>;

struct CPointerList<LEAPCORE::Command,16,4294967295,4> { /* PlaceHolder Structure */
};

typedef struct HksCompilerSettings HksCompilerSettings, *PHksCompilerSettings;

struct HksCompilerSettings { /* PlaceHolder Structure */
};

typedef struct LUI LUI, *PLUI;

struct LUI { /* PlaceHolder Structure */
};

typedef struct phys_wheel_collide_info phys_wheel_collide_info, *Pphys_wheel_collide_info;

struct phys_wheel_collide_info { /* PlaceHolder Structure */
};

typedef struct _NUI_TILT_OBJECTS _NUI_TILT_OBJECTS, *P_NUI_TILT_OBJECTS;

struct _NUI_TILT_OBJECTS { /* PlaceHolder Structure */
};

typedef struct overlay_info_t overlay_info_t, *Poverlay_info_t;

struct overlay_info_t { /* PlaceHolder Structure */
};

typedef enum demoBookmarkType {
} demoBookmarkType;

typedef struct rigid_body_constraint_hinge rigid_body_constraint_hinge, *Prigid_body_constraint_hinge;

struct rigid_body_constraint_hinge { /* PlaceHolder Structure */
};

typedef struct GfxReflectionProbeStreamPart GfxReflectionProbeStreamPart, *PGfxReflectionProbeStreamPart;

struct GfxReflectionProbeStreamPart { /* PlaceHolder Structure */
};

typedef struct uiInfo_s uiInfo_s, *PuiInfo_s;

struct uiInfo_s { /* PlaceHolder Structure */
};

typedef struct GfxLightRegionHull GfxLightRegionHull, *PGfxLightRegionHull;

struct GfxLightRegionHull { /* PlaceHolder Structure */
};

typedef struct TaskDefinition TaskDefinition, *PTaskDefinition;

struct TaskDefinition { /* PlaceHolder Structure */
};

typedef struct destructible_gamestate destructible_gamestate, *Pdestructible_gamestate;

struct destructible_gamestate { /* PlaceHolder Structure */
};

typedef enum MarkFragmentsAgainstEnum {
} MarkFragmentsAgainstEnum;

typedef struct __vector4 __vector4, *P__vector4;

struct __vector4 { /* PlaceHolder Structure */
};

typedef struct create_gjk_geom_collision_visitor create_gjk_geom_collision_visitor, *Pcreate_gjk_geom_collision_visitor;

struct create_gjk_geom_collision_visitor { /* PlaceHolder Structure */
};

typedef struct VehicleEngine VehicleEngine, *PVehicleEngine;

struct VehicleEngine { /* PlaceHolder Structure */
};

typedef struct bdUCDPublicKeyInfo bdUCDPublicKeyInfo, *PbdUCDPublicKeyInfo;

struct bdUCDPublicKeyInfo { /* PlaceHolder Structure */
};

typedef struct PublicProfileInfo PublicProfileInfo, *PPublicProfileInfo;

struct PublicProfileInfo { /* PlaceHolder Structure */
};

typedef struct MemoryNode MemoryNode, *PMemoryNode;

struct MemoryNode { /* PlaceHolder Structure */
};

typedef struct GfxCmdBufPrimState GfxCmdBufPrimState, *PGfxCmdBufPrimState;

struct GfxCmdBufPrimState { /* PlaceHolder Structure */
};

typedef union GPU_CONTEXTMISC GPU_CONTEXTMISC, *PGPU_CONTEXTMISC;

union GPU_CONTEXTMISC {
};

typedef struct bdRSAKey bdRSAKey, *PbdRSAKey;

struct bdRSAKey { /* PlaceHolder Structure */
};

typedef union CollisionAabbTreeIndex CollisionAabbTreeIndex, *PCollisionAabbTreeIndex;

union CollisionAabbTreeIndex {
};

typedef struct ClientTriggers ClientTriggers, *PClientTriggers;

struct ClientTriggers { /* PlaceHolder Structure */
};

typedef struct SndDspVoiceFilterState SndDspVoiceFilterState, *PSndDspVoiceFilterState;

struct SndDspVoiceFilterState { /* PlaceHolder Structure */
};

typedef enum expOperationEnum {
} expOperationEnum;

typedef struct mapping_data_t mapping_data_t, *Pmapping_data_t;

struct mapping_data_t { /* PlaceHolder Structure */
};

typedef struct SndAssetToLoad SndAssetToLoad, *PSndAssetToLoad;

struct SndAssetToLoad { /* PlaceHolder Structure */
};

typedef struct ddlDef_t ddlDef_t, *PddlDef_t;

struct ddlDef_t { /* PlaceHolder Structure */
};

typedef struct CNonBlockingQueue<XAUDIO2::CX2SourceVoiceWMA::SWMABufferParameters*> CNonBlockingQueue<XAUDIO2::CX2SourceVoiceWMA::SWMABufferParameters*>, *PCNonBlockingQueue<XAUDIO2::CX2SourceVoiceWMA::SWMABufferParameters*>;

struct CNonBlockingQueue<XAUDIO2::CX2SourceVoiceWMA::SWMABufferParameters*> { /* PlaceHolder Structure */
};

typedef struct _XSESSION_LOCAL_DETAILS _XSESSION_LOCAL_DETAILS, *P_XSESSION_LOCAL_DETAILS;

struct _XSESSION_LOCAL_DETAILS { /* PlaceHolder Structure */
};

typedef struct _D3DVIEWPORT9 _D3DVIEWPORT9, *P_D3DVIEWPORT9;

struct _D3DVIEWPORT9 { /* PlaceHolder Structure */
};

typedef struct debug_brush_info_t debug_brush_info_t, *Pdebug_brush_info_t;

struct debug_brush_info_t { /* PlaceHolder Structure */
};

typedef struct FxSpawnDefLooping FxSpawnDefLooping, *PFxSpawnDefLooping;

struct FxSpawnDefLooping { /* PlaceHolder Structure */
};

typedef struct ScriptStringList ScriptStringList, *PScriptStringList;

struct ScriptStringList { /* PlaceHolder Structure */
};

typedef struct fileShareUploadInterceptor fileShareUploadInterceptor, *PfileShareUploadInterceptor;

struct fileShareUploadInterceptor { /* PlaceHolder Structure */
};

typedef struct SndLocal SndLocal, *PSndLocal;

struct SndLocal { /* PlaceHolder Structure */
};

typedef union expressionRpnDataUnion expressionRpnDataUnion, *PexpressionRpnDataUnion;

union expressionRpnDataUnion {
};

typedef struct CPointerList<XAUDIO2::CX2SourceVoice::DeferredStartStopInfo,16,4294967295,0> CPointerList<XAUDIO2::CX2SourceVoice::DeferredStartStopInfo,16,4294967295,0>, *PCPointerList<XAUDIO2::CX2SourceVoice::DeferredStartStopInfo,16,4294967295,0>;

struct CPointerList<XAUDIO2::CX2SourceVoice::DeferredStartStopInfo,16,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct MaterialMemory MaterialMemory, *PMaterialMemory;

struct MaterialMemory { /* PlaceHolder Structure */
};

typedef struct bdURL bdURL, *PbdURL;

struct bdURL { /* PlaceHolder Structure */
};

typedef enum weapProjExposion_t {
} weapProjExposion_t;

typedef struct CPointerList<XAUDIO2::CPhysicalMemoryPool::CBlock::CRegion,8,4294967295,0> CPointerList<XAUDIO2::CPhysicalMemoryPool::CBlock::CRegion,8,4294967295,0>, *PCPointerList<XAUDIO2::CPhysicalMemoryPool::CBlock::CRegion,8,4294967295,0>;

struct CPointerList<XAUDIO2::CPhysicalMemoryPool::CBlock::CRegion,8,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct MaterialStreamRouting MaterialStreamRouting, *PMaterialStreamRouting;

struct MaterialStreamRouting { /* PlaceHolder Structure */
};

typedef struct SortData SortData, *PSortData;

struct SortData { /* PlaceHolder Structure */
};

typedef struct netadr_t netadr_t, *Pnetadr_t;

struct netadr_t { /* PlaceHolder Structure */
};

typedef struct uJson uJson, *PuJson;

struct uJson { /* PlaceHolder Structure */
};

typedef union FxElemDefVisuals FxElemDefVisuals, *PFxElemDefVisuals;

union FxElemDefVisuals {
};

typedef struct serverStaticHeader_t serverStaticHeader_t, *PserverStaticHeader_t;

struct serverStaticHeader_t { /* PlaceHolder Structure */
};

typedef struct XAnimTree_s XAnimTree_s, *PXAnimTree_s;

struct XAnimTree_s { /* PlaceHolder Structure */
};

typedef enum DynEntityType {
} DynEntityType;

typedef struct GfxPosFP16TexVertex GfxPosFP16TexVertex, *PGfxPosFP16TexVertex;

struct GfxPosFP16TexVertex { /* PlaceHolder Structure */
};

typedef struct bdFileInfo bdFileInfo, *PbdFileInfo;

struct bdFileInfo { /* PlaceHolder Structure */
};

typedef struct GfxWorldFogVolume GfxWorldFogVolume, *PGfxWorldFogVolume;

struct GfxWorldFogVolume { /* PlaceHolder Structure */
};

typedef struct scr_data_t scr_data_t, *Pscr_data_t;

struct scr_data_t { /* PlaceHolder Structure */
};

typedef union XAssetHeader XAssetHeader, *PXAssetHeader;

union XAssetHeader {
};

typedef union vec2_t vec2_t, *Pvec2_t;

union vec2_t {
};

typedef struct XAsset XAsset, *PXAsset;

struct XAsset { /* PlaceHolder Structure */
};

typedef struct cgMedia_t cgMedia_t, *PcgMedia_t;

struct cgMedia_t { /* PlaceHolder Structure */
};

typedef struct FxMarkTri FxMarkTri, *PFxMarkTri;

struct FxMarkTri { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<pathnode_parent_t> phys_simple_allocator<pathnode_parent_t>, *Pphys_simple_allocator<pathnode_parent_t>;

struct phys_simple_allocator<pathnode_parent_t> { /* PlaceHolder Structure */
};

typedef struct ClientTriggerAabbNode ClientTriggerAabbNode, *PClientTriggerAabbNode;

struct ClientTriggerAabbNode { /* PlaceHolder Structure */
};

typedef struct DataForLogging DataForLogging, *PDataForLogging;

struct DataForLogging { /* PlaceHolder Structure */
};

typedef struct RagdollDef RagdollDef, *PRagdollDef;

struct RagdollDef { /* PlaceHolder Structure */
};

typedef struct footstepEvent_t footstepEvent_t, *PfootstepEvent_t;

struct footstepEvent_t { /* PlaceHolder Structure */
};

typedef struct flameRender_s flameRender_s, *PflameRender_s;

struct flameRender_s { /* PlaceHolder Structure */
};

typedef struct weaponState_t weaponState_t, *PweaponState_t;

struct weaponState_t { /* PlaceHolder Structure */
};

typedef struct contact_t contact_t, *Pcontact_t;

struct contact_t { /* PlaceHolder Structure */
};

typedef struct clientActive_t clientActive_t, *PclientActive_t;

struct clientActive_t { /* PlaceHolder Structure */
};

typedef struct _D3DPWLGAMMA _D3DPWLGAMMA, *P_D3DPWLGAMMA;

struct _D3DPWLGAMMA { /* PlaceHolder Structure */
};

typedef struct MessageWindow MessageWindow, *PMessageWindow;

struct MessageWindow { /* PlaceHolder Structure */
};

typedef struct FxTrail FxTrail, *PFxTrail;

struct FxTrail { /* PlaceHolder Structure */
};

typedef struct bdMessagingGroup bdMessagingGroup, *PbdMessagingGroup;

struct bdMessagingGroup { /* PlaceHolder Structure */
};

typedef struct snd_autosim_play snd_autosim_play, *Psnd_autosim_play;

struct snd_autosim_play { /* PlaceHolder Structure */
};

typedef struct GfxLutVolume GfxLutVolume, *PGfxLutVolume;

struct GfxLutVolume { /* PlaceHolder Structure */
};

typedef struct NUIP_FRAME_PROCESSING_STATE NUIP_FRAME_PROCESSING_STATE, *PNUIP_FRAME_PROCESSING_STATE;

struct NUIP_FRAME_PROCESSING_STATE { /* PlaceHolder Structure */
};

typedef struct StackAllocator StackAllocator, *PStackAllocator;

struct StackAllocator { /* PlaceHolder Structure */
};

typedef struct bdSAckChunk bdSAckChunk, *PbdSAckChunk;

struct bdSAckChunk { /* PlaceHolder Structure */
};

typedef struct bdConsoleID bdConsoleID, *PbdConsoleID;

struct bdConsoleID { /* PlaceHolder Structure */
};

typedef struct bdAuthInfo bdAuthInfo, *PbdAuthInfo;

struct bdAuthInfo { /* PlaceHolder Structure */
};

typedef struct DpvsPlane DpvsPlane, *PDpvsPlane;

struct DpvsPlane { /* PlaceHolder Structure */
};

typedef struct bgs_t bgs_t, *Pbgs_t;

struct bgs_t { /* PlaceHolder Structure */
};

typedef struct GfxStreamedPartInfo GfxStreamedPartInfo, *PGfxStreamedPartInfo;

struct GfxStreamedPartInfo { /* PlaceHolder Structure */
};

typedef struct SndCsvParseEntry SndCsvParseEntry, *PSndCsvParseEntry;

struct SndCsvParseEntry { /* PlaceHolder Structure */
};

typedef struct bdBoolResult bdBoolResult, *PbdBoolResult;

struct bdBoolResult { /* PlaceHolder Structure */
};

typedef struct TraceThreadInfo TraceThreadInfo, *PTraceThreadInfo;

struct TraceThreadInfo { /* PlaceHolder Structure */
};

typedef struct NUIP_IMAGE_FRAME NUIP_IMAGE_FRAME, *PNUIP_IMAGE_FRAME;

struct NUIP_IMAGE_FRAME { /* PlaceHolder Structure */
};

typedef struct VehicleJitter VehicleJitter, *PVehicleJitter;

struct VehicleJitter { /* PlaceHolder Structure */
};

typedef struct GfxHeroLightTree GfxHeroLightTree, *PGfxHeroLightTree;

struct GfxHeroLightTree { /* PlaceHolder Structure */
};

typedef struct pc_thread_context_t pc_thread_context_t, *Ppc_thread_context_t;

struct pc_thread_context_t { /* PlaceHolder Structure */
};

typedef struct bdStatsInfoEx bdStatsInfoEx, *PbdStatsInfoEx;

struct bdStatsInfoEx { /* PlaceHolder Structure */
};

typedef enum OffhandSlot {
} OffhandSlot;

typedef struct VehicleGearData VehicleGearData, *PVehicleGearData;

struct VehicleGearData { /* PlaceHolder Structure */
};

typedef struct CCriticalSectionLock CCriticalSectionLock, *PCCriticalSectionLock;

struct CCriticalSectionLock { /* PlaceHolder Structure */
};

typedef struct ClipMaterial ClipMaterial, *PClipMaterial;

struct ClipMaterial { /* PlaceHolder Structure */
};

typedef struct physBatch physBatch, *PphysBatch;

struct physBatch { /* PlaceHolder Structure */
};

typedef struct QoSStatus QoSStatus, *PQoSStatus;

struct QoSStatus { /* PlaceHolder Structure */
};

typedef struct scrVmPub_t scrVmPub_t, *PscrVmPub_t;

struct scrVmPub_t { /* PlaceHolder Structure */
};

typedef struct bdSummaryMetaHandler bdSummaryMetaHandler, *PbdSummaryMetaHandler;

struct bdSummaryMetaHandler { /* PlaceHolder Structure */
};

typedef union TaggedIndex TaggedIndex, *PTaggedIndex;

union TaggedIndex {
};

typedef struct bdNotification bdNotification, *PbdNotification;

struct bdNotification { /* PlaceHolder Structure */
};

typedef struct TriggerHull TriggerHull, *PTriggerHull;

struct TriggerHull { /* PlaceHolder Structure */
};

typedef struct tagPOINT tagPOINT, *PtagPOINT;

struct tagPOINT { /* PlaceHolder Structure */
};

typedef struct CollisionPartition CollisionPartition, *PCollisionPartition;

struct CollisionPartition { /* PlaceHolder Structure */
};

typedef struct PublicTeamProfile PublicTeamProfile, *PPublicTeamProfile;

struct PublicTeamProfile { /* PlaceHolder Structure */
};

typedef struct ILeapLock ILeapLock, *PILeapLock;

struct ILeapLock { /* PlaceHolder Structure */
};

typedef struct SCHEMA_CONFORMANCE_INFO SCHEMA_CONFORMANCE_INFO, *PSCHEMA_CONFORMANCE_INFO;

struct SCHEMA_CONFORMANCE_INFO { /* PlaceHolder Structure */
};

typedef struct HksObject HksObject, *PHksObject;

struct HksObject { /* PlaceHolder Structure */
};

typedef struct clientConnection_t clientConnection_t, *PclientConnection_t;

struct clientConnection_t { /* PlaceHolder Structure */
};

typedef struct IKJointBones IKJointBones, *PIKJointBones;

struct IKJointBones { /* PlaceHolder Structure */
};

typedef struct cg_level_locals_t cg_level_locals_t, *Pcg_level_locals_t;

struct cg_level_locals_t { /* PlaceHolder Structure */
};

typedef struct _D3DRECT _D3DRECT, *P_D3DRECT;

struct _D3DRECT { /* PlaceHolder Structure */
};

typedef enum actor_think_result_t {
} actor_think_result_t;

typedef struct XDoll_ConstraintInfo XDoll_ConstraintInfo, *PXDoll_ConstraintInfo;

struct XDoll_ConstraintInfo { /* PlaceHolder Structure */
};

typedef struct dynent_hit dynent_hit, *Pdynent_hit;

struct dynent_hit { /* PlaceHolder Structure */
};

typedef union GPUSHADER_INSTRUCTION GPUSHADER_INSTRUCTION, *PGPUSHADER_INSTRUCTION;

union GPUSHADER_INSTRUCTION {
};

typedef struct ping_t ping_t, *Pping_t;

struct ping_t { /* PlaceHolder Structure */
};

typedef struct GSC_IMPORT_ITEM GSC_IMPORT_ITEM, *PGSC_IMPORT_ITEM;

struct GSC_IMPORT_ITEM { /* PlaceHolder Structure */
};

typedef struct bdReference<bdLobbyConnection> bdReference<bdLobbyConnection>, *PbdReference<bdLobbyConnection>;

struct bdReference<bdLobbyConnection> { /* PlaceHolder Structure */
};

typedef struct LocaleGeographicalRegionLookup LocaleGeographicalRegionLookup, *PLocaleGeographicalRegionLookup;

struct LocaleGeographicalRegionLookup { /* PlaceHolder Structure */
};

typedef struct CPointerList<XAUDIO2::CX2Engine::SubmixStage,1,4294967295,0> CPointerList<XAUDIO2::CX2Engine::SubmixStage,1,4294967295,0>, *PCPointerList<XAUDIO2::CX2Engine::SubmixStage,1,4294967295,0>;

struct CPointerList<XAUDIO2::CX2Engine::SubmixStage,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef enum SndOverlayType {
} SndOverlayType;

typedef struct FxPool<FxElem,FxElemContainer> FxPool<FxElem,FxElemContainer>, *PFxPool<FxElem,FxElemContainer>;

struct FxPool<FxElem,FxElemContainer> { /* PlaceHolder Structure */
};

typedef struct BrushWrapper BrushWrapper, *PBrushWrapper;

struct BrushWrapper { /* PlaceHolder Structure */
};

typedef struct Q_QUERYSTATE Q_QUERYSTATE, *PQ_QUERYSTATE;

struct Q_QUERYSTATE { /* PlaceHolder Structure */
};

typedef struct VisStateSampleReceive VisStateSampleReceive, *PVisStateSampleReceive;

struct VisStateSampleReceive { /* PlaceHolder Structure */
};

typedef struct bdLogSubscriber bdLogSubscriber, *PbdLogSubscriber;

struct bdLogSubscriber { /* PlaceHolder Structure */
};

typedef struct ddlRoot_t ddlRoot_t, *PddlRoot_t;

struct ddlRoot_t { /* PlaceHolder Structure */
};

typedef struct PCacheLeagueTeamInfo PCacheLeagueTeamInfo, *PPCacheLeagueTeamInfo;

struct PCacheLeagueTeamInfo { /* PlaceHolder Structure */
};

typedef struct SunLightParseParams SunLightParseParams, *PSunLightParseParams;

struct SunLightParseParams { /* PlaceHolder Structure */
};

typedef struct OcclusionQuery OcclusionQuery, *POcclusionQuery;

struct OcclusionQuery { /* PlaceHolder Structure */
};

typedef enum GPUTimerId {
} GPUTimerId;

typedef struct SSkinShaders SSkinShaders, *PSSkinShaders;

struct SSkinShaders { /* PlaceHolder Structure */
};

typedef struct SndVolumeGroup SndVolumeGroup, *PSndVolumeGroup;

struct SndVolumeGroup { /* PlaceHolder Structure */
};

typedef struct moveclip_t moveclip_t, *Pmoveclip_t;

struct moveclip_t { /* PlaceHolder Structure */
};

typedef struct ItemKeyHandler ItemKeyHandler, *PItemKeyHandler;

struct ItemKeyHandler { /* PlaceHolder Structure */
};

typedef struct svEntity_s svEntity_s, *PsvEntity_s;

struct svEntity_s { /* PlaceHolder Structure */
};

typedef enum _PixGroupsType {
} _PixGroupsType;

typedef struct r_globals_t r_globals_t, *Pr_globals_t;

struct r_globals_t { /* PlaceHolder Structure */
};

typedef struct XAPO_REGISTRATION_PROPERTIES XAPO_REGISTRATION_PROPERTIES, *PXAPO_REGISTRATION_PROPERTIES;

struct XAPO_REGISTRATION_PROPERTIES { /* PlaceHolder Structure */
};

typedef union GfxTexture GfxTexture, *PGfxTexture;

union GfxTexture {
};

typedef union pathnode_tree_info_t pathnode_tree_info_t, *Ppathnode_tree_info_t;

union pathnode_tree_info_t {
};

typedef struct level_locals_t level_locals_t, *Plevel_locals_t;

struct level_locals_t { /* PlaceHolder Structure */
};

typedef struct GfxConfiguration GfxConfiguration, *PGfxConfiguration;

struct GfxConfiguration { /* PlaceHolder Structure */
};

typedef struct AddonMapEnts AddonMapEnts, *PAddonMapEnts;

struct AddonMapEnts { /* PlaceHolder Structure */
};

typedef struct bdStreamSocket bdStreamSocket, *PbdStreamSocket;

struct bdStreamSocket { /* PlaceHolder Structure */
};

typedef struct FxPostLightInfo FxPostLightInfo, *PFxPostLightInfo;

struct FxPostLightInfo { /* PlaceHolder Structure */
};

typedef struct bdEventInfo bdEventInfo, *PbdEventInfo;

struct bdEventInfo { /* PlaceHolder Structure */
};

typedef struct badplace_t badplace_t, *Pbadplace_t;

struct badplace_t { /* PlaceHolder Structure */
};

typedef enum CubemapShot {
} CubemapShot;

typedef struct CompassZombie CompassZombie, *PCompassZombie;

struct CompassZombie { /* PlaceHolder Structure */
};

typedef enum ammoCounterClipType_t {
} ammoCounterClipType_t;

typedef struct phys_vec3 phys_vec3, *Pphys_vec3;

struct phys_vec3 { /* PlaceHolder Structure */
};

typedef struct bdProfileInfo bdProfileInfo, *PbdProfileInfo;

struct bdProfileInfo { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<pathnode_resized_links_t> phys_simple_allocator<pathnode_resized_links_t>, *Pphys_simple_allocator<pathnode_resized_links_t>;

struct phys_simple_allocator<pathnode_resized_links_t> { /* PlaceHolder Structure */
};

typedef struct scrVarGlob_t scrVarGlob_t, *PscrVarGlob_t;

struct scrVarGlob_t { /* PlaceHolder Structure */
};

typedef struct bdChannelInfo bdChannelInfo, *PbdChannelInfo;

struct bdChannelInfo { /* PlaceHolder Structure */
};

typedef struct SndVoice SndVoice, *PSndVoice;

struct SndVoice { /* PlaceHolder Structure */
};

typedef struct XAnimCalcAnimInfo XAnimCalcAnimInfo, *PXAnimCalcAnimInfo;

struct XAnimCalcAnimInfo { /* PlaceHolder Structure */
};

typedef struct FxElemVec3Range FxElemVec3Range, *PFxElemVec3Range;

struct FxElemVec3Range { /* PlaceHolder Structure */
};

typedef struct NitrousVehicle NitrousVehicle, *PNitrousVehicle;

struct NitrousVehicle { /* PlaceHolder Structure */
};

typedef struct NUIP_RUNTIME_STATE NUIP_RUNTIME_STATE, *PNUIP_RUNTIME_STATE;

struct NUIP_RUNTIME_STATE { /* PlaceHolder Structure */
};

typedef struct GlassDef GlassDef, *PGlassDef;

struct GlassDef { /* PlaceHolder Structure */
};

typedef struct team_move_context_t team_move_context_t, *Pteam_move_context_t;

struct team_move_context_t { /* PlaceHolder Structure */
};

typedef struct path_t path_t, *Ppath_t;

struct path_t { /* PlaceHolder Structure */
};

typedef struct LeaderboardFileShareRow LeaderboardFileShareRow, *PLeaderboardFileShareRow;

struct LeaderboardFileShareRow { /* PlaceHolder Structure */
};

typedef struct expressionEntry expressionEntry, *PexpressionEntry;

struct expressionEntry { /* PlaceHolder Structure */
};

typedef struct GfxPosTexVertex GfxPosTexVertex, *PGfxPosTexVertex;

struct GfxPosTexVertex { /* PlaceHolder Structure */
};

typedef struct TextureHeap TextureHeap, *PTextureHeap;

struct TextureHeap { /* PlaceHolder Structure */
};

typedef struct smodel_debug_info_t smodel_debug_info_t, *Psmodel_debug_info_t;

struct smodel_debug_info_t { /* PlaceHolder Structure */
};

typedef struct PhysPreset PhysPreset, *PPhysPreset;

struct PhysPreset { /* PlaceHolder Structure */
};

typedef struct GfxUI3DStack GfxUI3DStack, *PGfxUI3DStack;

struct GfxUI3DStack { /* PlaceHolder Structure */
};

typedef enum SaveType {
} SaveType;

typedef struct CPointerList<XAUDIO2::CX2Voice,1,4294967295,0> CPointerList<XAUDIO2::CX2Voice,1,4294967295,0>, *PCPointerList<XAUDIO2::CX2Voice,1,4294967295,0>;

struct CPointerList<XAUDIO2::CX2Voice,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct GfxCmdBufSourceState GfxCmdBufSourceState, *PGfxCmdBufSourceState;

struct GfxCmdBufSourceState { /* PlaceHolder Structure */
};

typedef enum LbColType {
} LbColType;

typedef struct GfxSunShadowProjection GfxSunShadowProjection, *PGfxSunShadowProjection;

struct GfxSunShadowProjection { /* PlaceHolder Structure */
};

typedef struct CPointerList<LEAPCORE::CBaseSkin,16,4294967295,0> CPointerList<LEAPCORE::CBaseSkin,16,4294967295,0>, *PCPointerList<LEAPCORE::CBaseSkin,16,4294967295,0>;

struct CPointerList<LEAPCORE::CBaseSkin,16,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct MaterialInfo MaterialInfo, *PMaterialInfo;

struct MaterialInfo { /* PlaceHolder Structure */
};

typedef struct GfxMetrics GfxMetrics, *PGfxMetrics;

struct GfxMetrics { /* PlaceHolder Structure */
};

typedef struct voiceCommunication_t voiceCommunication_t, *PvoiceCommunication_t;

struct voiceCommunication_t { /* PlaceHolder Structure */
};

typedef struct _gscBuiltinProfileInfo_t _gscBuiltinProfileInfo_t, *P_gscBuiltinProfileInfo_t;

struct _gscBuiltinProfileInfo_t { /* PlaceHolder Structure */
};

typedef struct bdReference<bdAddrHandle> bdReference<bdAddrHandle>, *PbdReference<bdAddrHandle>;

struct bdReference<bdAddrHandle> { /* PlaceHolder Structure */
};

typedef enum HEAD_PROPOSAL_ENGINE {
} HEAD_PROPOSAL_ENGINE;

typedef enum LaserOwnerEnum {
} LaserOwnerEnum;

typedef struct _NUI_SKELETON_FRAME _NUI_SKELETON_FRAME, *P_NUI_SKELETON_FRAME;

struct _NUI_SKELETON_FRAME { /* PlaceHolder Structure */
};

typedef struct pulse_sum_point pulse_sum_point, *Ppulse_sum_point;

struct pulse_sum_point { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<gjk_cylinder_t> phys_simple_allocator<gjk_cylinder_t>, *Pphys_simple_allocator<gjk_cylinder_t>;

struct phys_simple_allocator<gjk_cylinder_t> { /* PlaceHolder Structure */
};

typedef struct ExtraCamLodInfo ExtraCamLodInfo, *PExtraCamLodInfo;

struct ExtraCamLodInfo { /* PlaceHolder Structure */
};

typedef struct tlAtomicMutex tlAtomicMutex, *PtlAtomicMutex;

struct tlAtomicMutex { /* PlaceHolder Structure */
};

typedef struct pathnode_t pathnode_t, *Ppathnode_t;

struct pathnode_t { /* PlaceHolder Structure */
};

typedef struct cgCloud_t cgCloud_t, *PcgCloud_t;

struct cgCloud_t { /* PlaceHolder Structure */
};

typedef struct GfxDrawPrimArgs GfxDrawPrimArgs, *PGfxDrawPrimArgs;

struct GfxDrawPrimArgs { /* PlaceHolder Structure */
};

typedef struct bdLeagueTeamInfo bdLeagueTeamInfo, *PbdLeagueTeamInfo;

struct bdLeagueTeamInfo { /* PlaceHolder Structure */
};

typedef struct bdUnreliableSendWindow bdUnreliableSendWindow, *PbdUnreliableSendWindow;

struct bdUnreliableSendWindow { /* PlaceHolder Structure */
};

typedef struct SessionGraveYard SessionGraveYard, *PSessionGraveYard;

struct SessionGraveYard { /* PlaceHolder Structure */
};

typedef union cLeafBrushNodeData_t cLeafBrushNodeData_t, *PcLeafBrushNodeData_t;

union cLeafBrushNodeData_t {
};

typedef struct netFieldOrderInfo_t netFieldOrderInfo_t, *PnetFieldOrderInfo_t;

struct netFieldOrderInfo_t { /* PlaceHolder Structure */
};

typedef struct cLeafBrushNode_s cLeafBrushNode_s, *PcLeafBrushNode_s;

struct cLeafBrushNode_s { /* PlaceHolder Structure */
};

typedef struct segment segment, *Psegment;

struct segment { /* PlaceHolder Structure */
};

typedef struct PlayerDetails PlayerDetails, *PPlayerDetails;

struct PlayerDetails { /* PlaceHolder Structure */
};

typedef struct GfxSkyGridVolume GfxSkyGridVolume, *PGfxSkyGridVolume;

struct GfxSkyGridVolume { /* PlaceHolder Structure */
};

typedef struct _XGPOINT3D _XGPOINT3D, *P_XGPOINT3D;

struct _XGPOINT3D { /* PlaceHolder Structure */
};

typedef struct CPointerList<XAUDIO2::CX2Voice::CVoiceSend,1,4294967295,0> CPointerList<XAUDIO2::CX2Voice::CVoiceSend,1,4294967295,0>, *PCPointerList<XAUDIO2::CX2Voice::CVoiceSend,1,4294967295,0>;

struct CPointerList<XAUDIO2::CX2Voice::CVoiceSend,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct XAUDIO2_BUFFER XAUDIO2_BUFFER, *PXAUDIO2_BUFFER;

struct XAUDIO2_BUFFER { /* PlaceHolder Structure */
};

typedef struct destructible_hit destructible_hit, *Pdestructible_hit;

struct destructible_hit { /* PlaceHolder Structure */
};

typedef struct CPointerList<LEAPCORE::IGraphNode,16,4294967295,0> CPointerList<LEAPCORE::IGraphNode,16,4294967295,0>, *PCPointerList<LEAPCORE::IGraphNode,16,4294967295,0>;

struct CPointerList<LEAPCORE::IGraphNode,16,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct FxElemVisStateSample FxElemVisStateSample, *PFxElemVisStateSample;

struct FxElemVisStateSample { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<gjkcc_info> phys_simple_allocator<gjkcc_info>, *Pphys_simple_allocator<gjkcc_info>;

struct phys_simple_allocator<gjkcc_info> { /* PlaceHolder Structure */
};

typedef struct ProbeSorter ProbeSorter, *PProbeSorter;

struct ProbeSorter { /* PlaceHolder Structure */
};

typedef struct CPointerList<XAUDIO2::CLeapBuffer,16,4294967295,0> CPointerList<XAUDIO2::CLeapBuffer,16,4294967295,0>, *PCPointerList<XAUDIO2::CLeapBuffer,16,4294967295,0>;

struct CPointerList<XAUDIO2::CLeapBuffer,16,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct SessionJoinData SessionJoinData, *PSessionJoinData;

struct SessionJoinData { /* PlaceHolder Structure */
};

typedef struct focusItemDef_s focusItemDef_s, *PfocusItemDef_s;

struct focusItemDef_s { /* PlaceHolder Structure */
};

typedef struct GfxWorldVertexData1 GfxWorldVertexData1, *PGfxWorldVertexData1;

struct GfxWorldVertexData1 { /* PlaceHolder Structure */
};

typedef struct GfxStateBits GfxStateBits, *PGfxStateBits;

struct GfxStateBits { /* PlaceHolder Structure */
};

typedef struct bdSocketRouter bdSocketRouter, *PbdSocketRouter;

struct bdSocketRouter { /* PlaceHolder Structure */
};

typedef struct cLeafBrushNodeLeaf_t cLeafBrushNodeLeaf_t, *PcLeafBrushNodeLeaf_t;

struct cLeafBrushNodeLeaf_t { /* PlaceHolder Structure */
};

typedef struct FxElemAtlas FxElemAtlas, *PFxElemAtlas;

struct FxElemAtlas { /* PlaceHolder Structure */
};

typedef struct PartyMember PartyMember, *PPartyMember;

struct PartyMember { /* PlaceHolder Structure */
};

typedef struct refdef_t refdef_t, *Prefdef_t;

struct refdef_t { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<gjk_aabb_t> phys_simple_allocator<gjk_aabb_t>, *Pphys_simple_allocator<gjk_aabb_t>;

struct phys_simple_allocator<gjk_aabb_t> { /* PlaceHolder Structure */
};

typedef struct XAnim_s XAnim_s, *PXAnim_s;

struct XAnim_s { /* PlaceHolder Structure */
};

typedef struct ScriptCondition ScriptCondition, *PScriptCondition;

struct ScriptCondition { /* PlaceHolder Structure */
};

typedef union MaterialPixelShaderProgram MaterialPixelShaderProgram, *PMaterialPixelShaderProgram;

union MaterialPixelShaderProgram {
};

typedef struct SndRadverb SndRadverb, *PSndRadverb;

struct SndRadverb { /* PlaceHolder Structure */
};

typedef struct bdLeagueTeamMemberInfo bdLeagueTeamMemberInfo, *PbdLeagueTeamMemberInfo;

struct bdLeagueTeamMemberInfo { /* PlaceHolder Structure */
};

typedef struct CPointerList<IXAudio2EngineCallback,1,4294967295,0> CPointerList<IXAudio2EngineCallback,1,4294967295,0>, *PCPointerList<IXAudio2EngineCallback,1,4294967295,0>;

struct CPointerList<IXAudio2EngineCallback,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct FxEffect FxEffect, *PFxEffect;

struct FxEffect { /* PlaceHolder Structure */
};

typedef struct luaL_Reg luaL_Reg, *PluaL_Reg;

struct luaL_Reg { /* PlaceHolder Structure */
};

typedef struct XSurface XSurface, *PXSurface;

struct XSurface { /* PlaceHolder Structure */
};

typedef struct PhysGlob PhysGlob, *PPhysGlob;

struct PhysGlob { /* PlaceHolder Structure */
};

typedef struct bdAntiCheatResponses bdAntiCheatResponses, *PbdAntiCheatResponses;

struct bdAntiCheatResponses { /* PlaceHolder Structure */
};

typedef struct DSMEMTRACK DSMEMTRACK, *PDSMEMTRACK;

struct DSMEMTRACK { /* PlaceHolder Structure */
};

typedef struct CinematicGlob_Bink CinematicGlob_Bink, *PCinematicGlob_Bink;

struct CinematicGlob_Bink { /* PlaceHolder Structure */
};

typedef struct bdReference<bdByteBuffer> bdReference<bdByteBuffer>, *PbdReference<bdByteBuffer>;

struct bdReference<bdByteBuffer> { /* PlaceHolder Structure */
};

typedef struct bdHashTiger192 bdHashTiger192, *PbdHashTiger192;

struct bdHashTiger192 { /* PlaceHolder Structure */
};

typedef union GPU_COLORINFO GPU_COLORINFO, *PGPU_COLORINFO;

union GPU_COLORINFO {
};

typedef struct Replicator Replicator, *PReplicator;

struct Replicator { /* PlaceHolder Structure */
};

typedef union MaterialVertexShaderProgram MaterialVertexShaderProgram, *PMaterialVertexShaderProgram;

union MaterialVertexShaderProgram {
};

typedef struct bdAntiCheatChallenge bdAntiCheatChallenge, *PbdAntiCheatChallenge;

struct bdAntiCheatChallenge { /* PlaceHolder Structure */
};

typedef struct AnimStateDef AnimStateDef, *PAnimStateDef;

struct AnimStateDef { /* PlaceHolder Structure */
};

typedef struct bdArray<bdReference<bdConnection>_> bdArray<bdReference<bdConnection>_>, *PbdArray<bdReference<bdConnection>_>;

struct bdArray<bdReference<bdConnection>_> { /* PlaceHolder Structure */
};

typedef struct GfxViewParms GfxViewParms, *PGfxViewParms;

struct GfxViewParms { /* PlaceHolder Structure */
};

typedef struct GfxSceneEntity GfxSceneEntity, *PGfxSceneEntity;

struct GfxSceneEntity { /* PlaceHolder Structure */
};

typedef struct CBaseEndianBuffer CBaseEndianBuffer, *PCBaseEndianBuffer;

struct CBaseEndianBuffer { /* PlaceHolder Structure */
};

typedef struct PrivateTeamProfile PrivateTeamProfile, *PPrivateTeamProfile;

struct PrivateTeamProfile { /* PlaceHolder Structure */
};

typedef struct GfxBuffers GfxBuffers, *PGfxBuffers;

struct GfxBuffers { /* PlaceHolder Structure */
};

typedef struct GfxOutdoorBounds GfxOutdoorBounds, *PGfxOutdoorBounds;

struct GfxOutdoorBounds { /* PlaceHolder Structure */
};

typedef struct WeaponDef WeaponDef, *PWeaponDef;

struct WeaponDef { /* PlaceHolder Structure */
};

typedef struct OverviewProfile OverviewProfile, *POverviewProfile;

struct OverviewProfile { /* PlaceHolder Structure */
};

typedef enum eAttachment {
} eAttachment;

typedef struct bdCookieEchoChunk bdCookieEchoChunk, *PbdCookieEchoChunk;

struct bdCookieEchoChunk { /* PlaceHolder Structure */
};

typedef struct snd_ambient_collider snd_ambient_collider, *Psnd_ambient_collider;

struct snd_ambient_collider { /* PlaceHolder Structure */
};

typedef struct PhysGeomInfo PhysGeomInfo, *PPhysGeomInfo;

struct PhysGeomInfo { /* PlaceHolder Structure */
};

typedef struct XNKID XNKID, *PXNKID;

struct XNKID { /* PlaceHolder Structure */
};

typedef union GPU_PROGRAMCONTROL GPU_PROGRAMCONTROL, *PGPU_PROGRAMCONTROL;

union GPU_PROGRAMCONTROL {
};

typedef struct windowDef_t windowDef_t, *PwindowDef_t;

struct windowDef_t { /* PlaceHolder Structure */
};

typedef struct bdHeartbeatChunk bdHeartbeatChunk, *PbdHeartbeatChunk;

struct bdHeartbeatChunk { /* PlaceHolder Structure */
};

typedef struct Gesture Gesture, *PGesture;

struct Gesture { /* PlaceHolder Structure */
};

typedef struct dec4 dec4, *Pdec4;

struct dec4 { /* PlaceHolder Structure */
};

typedef struct bdTwitterSearchResult bdTwitterSearchResult, *PbdTwitterSearchResult;

struct bdTwitterSearchResult { /* PlaceHolder Structure */
};

typedef struct FxPool<FxTrail,FxTrail> FxPool<FxTrail,FxTrail>, *PFxPool<FxTrail,FxTrail>;

struct FxPool<FxTrail,FxTrail> { /* PlaceHolder Structure */
};

typedef struct bdCypher bdCypher, *PbdCypher;

struct bdCypher { /* PlaceHolder Structure */
};

typedef struct cscr_data_t cscr_data_t, *Pcscr_data_t;

struct cscr_data_t { /* PlaceHolder Structure */
};

typedef struct rigid_body_constraint_angular_actuator rigid_body_constraint_angular_actuator, *Prigid_body_constraint_angular_actuator;

struct rigid_body_constraint_angular_actuator { /* PlaceHolder Structure */
};

typedef struct FX_WindInfo FX_WindInfo, *PFX_WindInfo;

struct FX_WindInfo { /* PlaceHolder Structure */
};

typedef struct bdReference<bdDataChunk> bdReference<bdDataChunk>, *PbdReference<bdDataChunk>;

struct bdReference<bdDataChunk> { /* PlaceHolder Structure */
};

typedef struct pathpoint_t pathpoint_t, *Ppathpoint_t;

struct pathpoint_t { /* PlaceHolder Structure */
};

typedef struct D3DVertexBuffer D3DVertexBuffer, *PD3DVertexBuffer;

struct D3DVertexBuffer { /* PlaceHolder Structure */
};

typedef struct GfxWorldVertex GfxWorldVertex, *PGfxWorldVertex;

struct GfxWorldVertex { /* PlaceHolder Structure */
};

typedef enum ai_teammove_t {
} ai_teammove_t;

typedef struct bdStatsInfo bdStatsInfo, *PbdStatsInfo;

struct bdStatsInfo { /* PlaceHolder Structure */
};

typedef struct bdSessionID bdSessionID, *PbdSessionID;

struct bdSessionID { /* PlaceHolder Structure */
};

typedef struct _NUI_HEAD_POSITION_FRAME _NUI_HEAD_POSITION_FRAME, *P_NUI_HEAD_POSITION_FRAME;

struct _NUI_HEAD_POSITION_FRAME { /* PlaceHolder Structure */
};

typedef struct flameSmoke_t flameSmoke_t, *PflameSmoke_t;

struct flameSmoke_t { /* PlaceHolder Structure */
};

typedef struct bdByteBuffer bdByteBuffer, *PbdByteBuffer;

struct bdByteBuffer { /* PlaceHolder Structure */
};

typedef struct SnapshotInfo_s SnapshotInfo_s, *PSnapshotInfo_s;

struct SnapshotInfo_s { /* PlaceHolder Structure */
};

typedef struct colgeom_visitor_t colgeom_visitor_t, *Pcolgeom_visitor_t;

struct colgeom_visitor_t { /* PlaceHolder Structure */
};

typedef struct nrm3_10_11_11 nrm3_10_11_11, *Pnrm3_10_11_11;

struct nrm3_10_11_11 { /* PlaceHolder Structure */
};

typedef struct MOSState MOSState, *PMOSState;

struct MOSState { /* PlaceHolder Structure */
};

typedef struct gunLevelRow_t gunLevelRow_t, *PgunLevelRow_t;

struct gunLevelRow_t { /* PlaceHolder Structure */
};

typedef enum LbUpdateType {
} LbUpdateType;

typedef struct GlassUpdateCmd GlassUpdateCmd, *PGlassUpdateCmd;

struct GlassUpdateCmd { /* PlaceHolder Structure */
};

typedef struct CXAPOBase CXAPOBase, *PCXAPOBase;

struct CXAPOBase { /* PlaceHolder Structure */
};

typedef struct imageReadInfo_t imageReadInfo_t, *PimageReadInfo_t;

struct imageReadInfo_t { /* PlaceHolder Structure */
};

typedef struct EXT_List<LocalizeEntry> EXT_List<LocalizeEntry>, *PEXT_List<LocalizeEntry>;

struct EXT_List<LocalizeEntry> { /* PlaceHolder Structure */
};

typedef struct GlassClient GlassClient, *PGlassClient;

struct GlassClient { /* PlaceHolder Structure */
};

typedef struct D3DBaseTexture D3DBaseTexture, *PD3DBaseTexture;

struct D3DBaseTexture { /* PlaceHolder Structure */
};

typedef struct s_mutePlyerData s_mutePlyerData, *Ps_mutePlyerData;

struct s_mutePlyerData { /* PlaceHolder Structure */
};

typedef struct LeapPerformanceData LeapPerformanceData, *PLeapPerformanceData;

struct LeapPerformanceData { /* PlaceHolder Structure */
};

typedef struct bdTeamInfo bdTeamInfo, *PbdTeamInfo;

struct bdTeamInfo { /* PlaceHolder Structure */
};

typedef enum language_t {
} language_t;

typedef struct GSC_OBJ GSC_OBJ, *PGSC_OBJ;

struct GSC_OBJ { /* PlaceHolder Structure */
};

typedef struct SkinnedVertsDef SkinnedVertsDef, *PSkinnedVertsDef;

struct SkinnedVertsDef { /* PlaceHolder Structure */
};

typedef struct ExtraCamClientStateRestore ExtraCamClientStateRestore, *PExtraCamClientStateRestore;

struct ExtraCamClientStateRestore { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<mover_info_t> phys_simple_allocator<mover_info_t>, *Pphys_simple_allocator<mover_info_t>;

struct phys_simple_allocator<mover_info_t> { /* PlaceHolder Structure */
};

typedef struct GfxDrawConsts GfxDrawConsts, *PGfxDrawConsts;

struct GfxDrawConsts { /* PlaceHolder Structure */
};

typedef struct bdMailBody bdMailBody, *PbdMailBody;

struct bdMailBody { /* PlaceHolder Structure */
};

typedef struct DynEnt_BurnData DynEnt_BurnData, *PDynEnt_BurnData;

struct DynEnt_BurnData { /* PlaceHolder Structure */
};

typedef struct bdSocket bdSocket, *PbdSocket;

struct bdSocket { /* PlaceHolder Structure */
};

typedef struct PartyInfo PartyInfo, *PPartyInfo;

struct PartyInfo { /* PlaceHolder Structure */
};

typedef struct pathnode_constant_t pathnode_constant_t, *Ppathnode_constant_t;

struct pathnode_constant_t { /* PlaceHolder Structure */
};

typedef struct bdLinkedList<bdReference<bdConnection>_> bdLinkedList<bdReference<bdConnection>_>, *PbdLinkedList<bdReference<bdConnection>_>;

struct bdLinkedList<bdReference<bdConnection>_> { /* PlaceHolder Structure */
};

typedef struct bdUnreliableReceiveWindow bdUnreliableReceiveWindow, *PbdUnreliableReceiveWindow;

struct bdUnreliableReceiveWindow { /* PlaceHolder Structure */
};

typedef enum GamepadPhysicalAxis {
} GamepadPhysicalAxis;

typedef struct GfxWorldStreamInfo GfxWorldStreamInfo, *PGfxWorldStreamInfo;

struct GfxWorldStreamInfo { /* PlaceHolder Structure */
};

typedef struct bdCommerceWriter bdCommerceWriter, *PbdCommerceWriter;

struct bdCommerceWriter { /* PlaceHolder Structure */
};

typedef struct bdHash bdHash, *PbdHash;

struct bdHash { /* PlaceHolder Structure */
};

typedef struct client_t client_t, *Pclient_t;

struct client_t { /* PlaceHolder Structure */
};

typedef struct VehicleParameter VehicleParameter, *PVehicleParameter;

struct VehicleParameter { /* PlaceHolder Structure */
};

typedef struct bdArray<bdInetAddr> bdArray<bdInetAddr>, *PbdArray<bdInetAddr>;

struct bdArray<bdInetAddr> { /* PlaceHolder Structure */
};

typedef struct _KDPC _KDPC, *P_KDPC;

struct _KDPC { /* PlaceHolder Structure */
};

typedef struct jqWorkerCmd jqWorkerCmd, *PjqWorkerCmd;

struct jqWorkerCmd { /* PlaceHolder Structure */
};

typedef struct MatchState MatchState, *PMatchState;

struct MatchState { /* PlaceHolder Structure */
};

typedef struct GfxVertexShaderLoadDef GfxVertexShaderLoadDef, *PGfxVertexShaderLoadDef;

struct GfxVertexShaderLoadDef { /* PlaceHolder Structure */
};

typedef struct bdLinkedList<bdQoSProbe::bdQoSProbeEntryWrapper*> bdLinkedList<bdQoSProbe::bdQoSProbeEntryWrapper*>, *PbdLinkedList<bdQoSProbe::bdQoSProbeEntryWrapper*>;

struct bdLinkedList<bdQoSProbe::bdQoSProbeEntryWrapper*> { /* PlaceHolder Structure */
};

typedef struct CoronaState CoronaState, *PCoronaState;

struct CoronaState { /* PlaceHolder Structure */
};

typedef struct CAPOXHV CAPOXHV, *PCAPOXHV;

struct CAPOXHV { /* PlaceHolder Structure */
};

typedef struct bdLobbyEventHandler bdLobbyEventHandler, *PbdLobbyEventHandler;

struct bdLobbyEventHandler { /* PlaceHolder Structure */
};

typedef struct pulse_sum_angular pulse_sum_angular, *Ppulse_sum_angular;

struct pulse_sum_angular { /* PlaceHolder Structure */
};

typedef struct NUIP_DETROIT_RUNTIME_STATE NUIP_DETROIT_RUNTIME_STATE, *PNUIP_DETROIT_RUNTIME_STATE;

struct NUIP_DETROIT_RUNTIME_STATE { /* PlaceHolder Structure */
};

typedef struct CgEntCollWorld CgEntCollWorld, *PCgEntCollWorld;

struct CgEntCollWorld { /* PlaceHolder Structure */
};

typedef struct colgeom_visitor_inlined_t<200> colgeom_visitor_inlined_t<200>, *Pcolgeom_visitor_inlined_t<200>;

struct colgeom_visitor_inlined_t<200> { /* PlaceHolder Structure */
};

typedef struct dwLobbyEventHandler dwLobbyEventHandler, *PdwLobbyEventHandler;

struct dwLobbyEventHandler { /* PlaceHolder Structure */
};

typedef enum R_StreamAllocResult {
} R_StreamAllocResult;

typedef struct CollisionBorder CollisionBorder, *PCollisionBorder;

struct CollisionBorder { /* PlaceHolder Structure */
};

typedef struct bdRemoteTask bdRemoteTask, *PbdRemoteTask;

struct bdRemoteTask { /* PlaceHolder Structure */
};

typedef struct udec4 udec4, *Pudec4;

struct udec4 { /* PlaceHolder Structure */
};

typedef struct bdEventLogID bdEventLogID, *PbdEventLogID;

struct bdEventLogID { /* PlaceHolder Structure */
};

typedef struct Collmap Collmap, *PCollmap;

struct Collmap { /* PlaceHolder Structure */
};

typedef struct scrParserGlob_t scrParserGlob_t, *PscrParserGlob_t;

struct scrParserGlob_t { /* PlaceHolder Structure */
};

typedef struct sd_voice sd_voice, *Psd_voice;

struct sd_voice { /* PlaceHolder Structure */
};

typedef struct bdAntiCheatChallenges bdAntiCheatChallenges, *PbdAntiCheatChallenges;

struct bdAntiCheatChallenges { /* PlaceHolder Structure */
};

typedef struct jqAtomicQueue<jqConditionalQueue*,32> jqAtomicQueue<jqConditionalQueue*,32>, *PjqAtomicQueue<jqConditionalQueue*,32>;

struct jqAtomicQueue<jqConditionalQueue*,32> { /* PlaceHolder Structure */
};

typedef struct view_limits_t view_limits_t, *Pview_limits_t;

struct view_limits_t { /* PlaceHolder Structure */
};

typedef struct csinfo_t csinfo_t, *Pcsinfo_t;

struct csinfo_t { /* PlaceHolder Structure */
};

typedef struct bdCypherAES bdCypherAES, *PbdCypherAES;

struct bdCypherAES { /* PlaceHolder Structure */
};

typedef struct axis_aligned_sweep_and_prune axis_aligned_sweep_and_prune, *Paxis_aligned_sweep_and_prune;

struct axis_aligned_sweep_and_prune { /* PlaceHolder Structure */
};

typedef struct snapshot_s snapshot_s, *Psnapshot_s;

struct snapshot_s { /* PlaceHolder Structure */
};

typedef struct MaterialsForMipCount MaterialsForMipCount, *PMaterialsForMipCount;

struct MaterialsForMipCount { /* PlaceHolder Structure */
};

typedef enum DemoType {
} DemoType;

typedef struct demoMain demoMain, *PdemoMain;

struct demoMain { /* PlaceHolder Structure */
};

typedef struct bdHMacSHA1 bdHMacSHA1, *PbdHMacSHA1;

struct bdHMacSHA1 { /* PlaceHolder Structure */
};

typedef enum LaserLightEnum {
} LaserLightEnum;

typedef struct bdYouTubeAuthorizationCode bdYouTubeAuthorizationCode, *PbdYouTubeAuthorizationCode;

struct bdYouTubeAuthorizationCode { /* PlaceHolder Structure */
};

typedef struct MapEnts MapEnts, *PMapEnts;

struct MapEnts { /* PlaceHolder Structure */
};

typedef struct bdShutdownCompleteChunk bdShutdownCompleteChunk, *PbdShutdownCompleteChunk;

struct bdShutdownCompleteChunk { /* PlaceHolder Structure */
};

typedef struct GrassWind GrassWind, *PGrassWind;

struct GrassWind { /* PlaceHolder Structure */
};

typedef struct CNonBlockingQueue<XAUDIO2::CX2Engine::MusicCommand*> CNonBlockingQueue<XAUDIO2::CX2Engine::MusicCommand*>, *PCNonBlockingQueue<XAUDIO2::CX2Engine::MusicCommand*>;

struct CNonBlockingQueue<XAUDIO2::CX2Engine::MusicCommand*> { /* PlaceHolder Structure */
};

typedef struct bdMailHeader bdMailHeader, *PbdMailHeader;

struct bdMailHeader { /* PlaceHolder Structure */
};

typedef struct CustomSearchInfo_FindPathWithLOS CustomSearchInfo_FindPathWithLOS, *PCustomSearchInfo_FindPathWithLOS;

struct CustomSearchInfo_FindPathWithLOS { /* PlaceHolder Structure */
};

typedef struct gjk_base_t gjk_base_t, *Pgjk_base_t;

struct gjk_base_t { /* PlaceHolder Structure */
};

typedef struct WalkPathNodeData WalkPathNodeData, *PWalkPathNodeData;

struct WalkPathNodeData { /* PlaceHolder Structure */
};

typedef struct GfxLightGrid GfxLightGrid, *PGfxLightGrid;

struct GfxLightGrid { /* PlaceHolder Structure */
};

typedef struct phys_inplace_avl_tree<centity_t_const*,auto_rigid_body,auto_rigid_body> phys_inplace_avl_tree<centity_t_const*,auto_rigid_body,auto_rigid_body>, *Pphys_inplace_avl_tree<centity_t_const*,auto_rigid_body,auto_rigid_body>;

struct phys_inplace_avl_tree<centity_t_const*,auto_rigid_body,auto_rigid_body> { /* PlaceHolder Structure */
};

typedef enum _XMEMCODEC_TYPE {
} _XMEMCODEC_TYPE;

typedef struct bdRichPresenceInfo bdRichPresenceInfo, *PbdRichPresenceInfo;

struct bdRichPresenceInfo { /* PlaceHolder Structure */
};

typedef enum _MEMORY_REGION_TYPE {
} _MEMORY_REGION_TYPE;

typedef struct bdLeagueUserTeamResult bdLeagueUserTeamResult, *PbdLeagueUserTeamResult;

struct bdLeagueUserTeamResult { /* PlaceHolder Structure */
};

typedef union GPU_SURFACEINFO GPU_SURFACEINFO, *PGPU_SURFACEINFO;

union GPU_SURFACEINFO {
};

typedef struct Twitch Twitch, *PTwitch;

struct Twitch { /* PlaceHolder Structure */
};

typedef struct bdLinkedList<bdReference<bdChunk>_> bdLinkedList<bdReference<bdChunk>_>, *PbdLinkedList<bdReference<bdChunk>_>;

struct bdLinkedList<bdReference<bdChunk>_> { /* PlaceHolder Structure */
};

typedef enum demoHighlightReelPlayerPriority {
} demoHighlightReelPlayerPriority;

typedef struct CPointerList<void,1,64,0> CPointerList<void,1,64,0>, *PCPointerList<void,1,64,0>;

struct CPointerList<void,1,64,0> { /* PlaceHolder Structure */
};

typedef struct FxMarksSystem FxMarksSystem, *PFxMarksSystem;

struct FxMarksSystem { /* PlaceHolder Structure */
};

typedef struct cdl_proftimer cdl_proftimer, *Pcdl_proftimer;

struct cdl_proftimer { /* PlaceHolder Structure */
};

typedef struct flameChunk_s flameChunk_s, *PflameChunk_s;

struct flameChunk_s { /* PlaceHolder Structure */
};

typedef struct jqBatchGroup jqBatchGroup, *PjqBatchGroup;

struct jqBatchGroup { /* PlaceHolder Structure */
};

typedef struct phys_free_list<VehicleParameter> phys_free_list<VehicleParameter>, *Pphys_free_list<VehicleParameter>;

struct phys_free_list<VehicleParameter> { /* PlaceHolder Structure */
};

typedef struct clientMouse_t clientMouse_t, *PclientMouse_t;

struct clientMouse_t { /* PlaceHolder Structure */
};

typedef struct phys_simple_allocator<gjk_brush_t> phys_simple_allocator<gjk_brush_t>, *Pphys_simple_allocator<gjk_brush_t>;

struct phys_simple_allocator<gjk_brush_t> { /* PlaceHolder Structure */
};

typedef struct bdCounterValue bdCounterValue, *PbdCounterValue;

struct bdCounterValue { /* PlaceHolder Structure */
};

typedef struct GlassRenderer GlassRenderer, *PGlassRenderer;

struct GlassRenderer { /* PlaceHolder Structure */
};

typedef struct XSurfaceCollisionLeaf XSurfaceCollisionLeaf, *PXSurfaceCollisionLeaf;

struct XSurfaceCollisionLeaf { /* PlaceHolder Structure */
};

typedef union FxElemDefUnion FxElemDefUnion, *PFxElemDefUnion;

union FxElemDefUnion {
};

typedef struct gjk_unique_id_database_t gjk_unique_id_database_t, *Pgjk_unique_id_database_t;

struct gjk_unique_id_database_t { /* PlaceHolder Structure */
};

typedef struct vidConfig_t vidConfig_t, *PvidConfig_t;

struct vidConfig_t { /* PlaceHolder Structure */
};

typedef struct bdLeagueSubdivisionResult bdLeagueSubdivisionResult, *PbdLeagueSubdivisionResult;

struct bdLeagueSubdivisionResult { /* PlaceHolder Structure */
};

typedef struct bdTag bdTag, *PbdTag;

struct bdTag { /* PlaceHolder Structure */
};

typedef struct bdHTTPWrapper bdHTTPWrapper, *PbdHTTPWrapper;

struct bdHTTPWrapper { /* PlaceHolder Structure */
};

typedef struct GfxWindowParms GfxWindowParms, *PGfxWindowParms;

struct GfxWindowParms { /* PlaceHolder Structure */
};

typedef struct ScriptableConstant ScriptableConstant, *PScriptableConstant;

struct ScriptableConstant { /* PlaceHolder Structure */
};

typedef struct scrMemTreePub_t scrMemTreePub_t, *PscrMemTreePub_t;

struct scrMemTreePub_t { /* PlaceHolder Structure */
};

typedef struct XMVECTORU32 XMVECTORU32, *PXMVECTORU32;

struct XMVECTORU32 { /* PlaceHolder Structure */
};

typedef struct RopeRenderInfo RopeRenderInfo, *PRopeRenderInfo;

struct RopeRenderInfo { /* PlaceHolder Structure */
};

typedef struct bdChannelMember bdChannelMember, *PbdChannelMember;

struct bdChannelMember { /* PlaceHolder Structure */
};

typedef struct FxBillboardTrim FxBillboardTrim, *PFxBillboardTrim;

struct FxBillboardTrim { /* PlaceHolder Structure */
};

typedef struct vec16sb_sat vec16sb_sat, *Pvec16sb_sat;

struct vec16sb_sat { /* PlaceHolder Structure */
};

typedef struct CPointerList<XAUDIO2::CX2SourceVoice,1,4294967295,0> CPointerList<XAUDIO2::CX2SourceVoice,1,4294967295,0>, *PCPointerList<XAUDIO2::CX2SourceVoice,1,4294967295,0>;

struct CPointerList<XAUDIO2::CX2SourceVoice,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct sd_globals sd_globals, *Psd_globals;

struct sd_globals { /* PlaceHolder Structure */
};

typedef enum _D3DSAMPLERSTATETYPE {
} _D3DSAMPLERSTATETYPE;

typedef struct CPointerList<XAUDIO2::CX2SourceVoiceWMA::SWMABufferParameters,1,64,0> CPointerList<XAUDIO2::CX2SourceVoiceWMA::SWMABufferParameters,1,64,0>, *PCPointerList<XAUDIO2::CX2SourceVoiceWMA::SWMABufferParameters,1,64,0>;

struct CPointerList<XAUDIO2::CX2SourceVoiceWMA::SWMABufferParameters,1,64,0> { /* PlaceHolder Structure */
};

typedef struct GfxDisplayInfo GfxDisplayInfo, *PGfxDisplayInfo;

struct GfxDisplayInfo { /* PlaceHolder Structure */
};

typedef struct ray2_t ray2_t, *Pray2_t;

struct ray2_t { /* PlaceHolder Structure */
};

typedef struct bdCategorizedRatingInfo bdCategorizedRatingInfo, *PbdCategorizedRatingInfo;

struct bdCategorizedRatingInfo { /* PlaceHolder Structure */
};

typedef union FxElemVisuals FxElemVisuals, *PFxElemVisuals;

union FxElemVisuals {
};

typedef struct bdLeagueStatsInfo bdLeagueStatsInfo, *PbdLeagueStatsInfo;

struct bdLeagueStatsInfo { /* PlaceHolder Structure */
};

typedef struct bdSessionParams bdSessionParams, *PbdSessionParams;

struct bdSessionParams { /* PlaceHolder Structure */
};

typedef struct bdRatingInfo bdRatingInfo, *PbdRatingInfo;

struct bdRatingInfo { /* PlaceHolder Structure */
};

typedef struct CNonBlockingQueue<LEAPCORE::Command*> CNonBlockingQueue<LEAPCORE::Command*>, *PCNonBlockingQueue<LEAPCORE::Command*>;

struct CNonBlockingQueue<LEAPCORE::Command*> { /* PlaceHolder Structure */
};

typedef enum SndFileLoadingState {
} SndFileLoadingState;

typedef struct bdContentStreamingBase bdContentStreamingBase, *PbdContentStreamingBase;

struct bdContentStreamingBase { /* PlaceHolder Structure */
};

typedef struct Identity Identity, *PIdentity;

struct Identity { /* PlaceHolder Structure */
};

typedef struct bdShutdownAckChunk bdShutdownAckChunk, *PbdShutdownAckChunk;

struct bdShutdownAckChunk { /* PlaceHolder Structure */
};

typedef struct bdFileMetaData bdFileMetaData, *PbdFileMetaData;

struct bdFileMetaData { /* PlaceHolder Structure */
};

typedef struct r_SkinConditions r_SkinConditions, *Pr_SkinConditions;

struct r_SkinConditions { /* PlaceHolder Structure */
};

typedef struct _XCAMERA_SKELETON _XCAMERA_SKELETON, *P_XCAMERA_SKELETON;

struct _XCAMERA_SKELETON { /* PlaceHolder Structure */
};

typedef struct bdConnection bdConnection, *PbdConnection;

struct bdConnection { /* PlaceHolder Structure */
};

typedef struct bdMessage bdMessage, *PbdMessage;

struct bdMessage { /* PlaceHolder Structure */
};

typedef struct bdTencentAASRecord bdTencentAASRecord, *PbdTencentAASRecord;

struct bdTencentAASRecord { /* PlaceHolder Structure */
};

typedef struct CPointerList<LeapVoicePacket,2,4294967295,2> CPointerList<LeapVoicePacket,2,4294967295,2>, *PCPointerList<LeapVoicePacket,2,4294967295,2>;

struct CPointerList<LeapVoicePacket,2,4294967295,2> { /* PlaceHolder Structure */
};

typedef struct bdUploadInterceptor bdUploadInterceptor, *PbdUploadInterceptor;

struct bdUploadInterceptor { /* PlaceHolder Structure */
};

typedef struct CPointerList<LEAPCORE::CRendererConnection,1,4294967295,0> CPointerList<LEAPCORE::CRendererConnection,1,4294967295,0>, *PCPointerList<LEAPCORE::CRendererConnection,1,4294967295,0>;

struct CPointerList<LEAPCORE::CRendererConnection,1,4294967295,0> { /* PlaceHolder Structure */
};

typedef struct bdLinkable bdLinkable, *PbdLinkable;

struct bdLinkable { /* PlaceHolder Structure */
};

typedef struct bdUCDAccountInfo bdUCDAccountInfo, *PbdUCDAccountInfo;

struct bdUCDAccountInfo { /* PlaceHolder Structure */
};

typedef struct vec8sh vec8sh, *Pvec8sh;

struct vec8sh { /* PlaceHolder Structure */
};

typedef enum XONLINE_NAT_TYPE {
} XONLINE_NAT_TYPE;

typedef struct cg_t cg_t, *Pcg_t;

struct cg_t { /* PlaceHolder Structure */
};

typedef struct bdFileData bdFileData, *PbdFileData;

struct bdFileData { /* PlaceHolder Structure */
};

typedef struct bdLinkedList<bdUnicastConnection::bdControlChunkStore> bdLinkedList<bdUnicastConnection::bdControlChunkStore>, *PbdLinkedList<bdUnicastConnection::bdControlChunkStore>;

struct bdLinkedList<bdUnicastConnection::bdControlChunkStore> { /* PlaceHolder Structure */
};

typedef enum LitPhaseID {
} LitPhaseID;

typedef struct bdShutdownChunk bdShutdownChunk, *PbdShutdownChunk;

struct bdShutdownChunk { /* PlaceHolder Structure */
};

typedef enum _ST_SKELETON_POSITION_INDEX {
} _ST_SKELETON_POSITION_INDEX;

typedef struct gjk_polygon_cylinder_t gjk_polygon_cylinder_t, *Pgjk_polygon_cylinder_t;

struct gjk_polygon_cylinder_t { /* PlaceHolder Structure */
};

typedef struct CConformanceList CConformanceList, *PCConformanceList;

struct CConformanceList { /* PlaceHolder Structure */
};

typedef struct col_context_t col_context_t, *Pcol_context_t;

struct col_context_t { /* PlaceHolder Structure */
};

typedef struct colgeom_visitor_inlined_t<500> colgeom_visitor_inlined_t<500>, *Pcolgeom_visitor_inlined_t<500>;

struct colgeom_visitor_inlined_t<500> { /* PlaceHolder Structure */
};

typedef enum XMP_SETPLAYBACKCONTROLLERREQUEST {
} XMP_SETPLAYBACKCONTROLLERREQUEST;

typedef struct minspec_mutex minspec_mutex, *Pminspec_mutex;

struct minspec_mutex { /* PlaceHolder Structure */
};

typedef struct bdTeamProfile bdTeamProfile, *PbdTeamProfile;

struct bdTeamProfile { /* PlaceHolder Structure */
};

typedef struct bdLinkedList<bdReference<bdMessage>_> bdLinkedList<bdReference<bdMessage>_>, *PbdLinkedList<bdReference<bdMessage>_>;

struct bdLinkedList<bdReference<bdMessage>_> { /* PlaceHolder Structure */
};

typedef struct bdArray<bdAntiCheatChallenge> bdArray<bdAntiCheatChallenge>, *PbdArray<bdAntiCheatChallenge>;

struct bdArray<bdAntiCheatChallenge> { /* PlaceHolder Structure */
};

typedef struct bdHMac bdHMac, *PbdHMac;

struct bdHMac { /* PlaceHolder Structure */
};

typedef enum Phys_SurfaceType {
} Phys_SurfaceType;

typedef struct serverStatic_t serverStatic_t, *PserverStatic_t;

struct serverStatic_t { /* PlaceHolder Structure */
};

typedef struct bdReferencable bdReferencable, *PbdReferencable;

struct bdReferencable { /* PlaceHolder Structure */
};

typedef struct Node Node, *PNode;

struct Node { /* PlaceHolder Structure */
};

typedef struct NodeBlock NodeBlock, *PNodeBlock;

struct NodeBlock { /* PlaceHolder Structure */
};

typedef struct _WMAPlayerInfo _WMAPlayerInfo, *P_WMAPlayerInfo;

struct _WMAPlayerInfo { /* PlaceHolder Structure */
};

typedef struct _DRC _DRC, *P_DRC;

struct _DRC { /* PlaceHolder Structure */
};

typedef struct BufScaleDelay BufScaleDelay, *PBufScaleDelay;

struct BufScaleDelay { /* PlaceHolder Structure */
};

typedef struct CAudioObject CAudioObject, *PCAudioObject;

struct CAudioObject { /* PlaceHolder Structure */
};

typedef struct CChannelGroupInfo CChannelGroupInfo, *PCChannelGroupInfo;

struct CChannelGroupInfo { /* PlaceHolder Structure */
};

typedef struct PerChannelInfo PerChannelInfo, *PPerChannelInfo;

struct PerChannelInfo { /* PlaceHolder Structure */
};

typedef struct _PCMFormat _PCMFormat, *P_PCMFormat;

struct _PCMFormat { /* PlaceHolder Structure */
};

typedef struct LMSPredictor LMSPredictor, *PLMSPredictor;

struct LMSPredictor { /* PlaceHolder Structure */
};

typedef struct CAudioObjectDecoder CAudioObjectDecoder, *PCAudioObjectDecoder;

struct CAudioObjectDecoder { /* PlaceHolder Structure */
};

typedef struct _audecGetPCMParams _audecGetPCMParams, *P_audecGetPCMParams;

struct _audecGetPCMParams { /* PlaceHolder Structure */
};

typedef struct WMARateEntry_tag WMARateEntry_tag, *PWMARateEntry_tag;

struct WMARateEntry_tag { /* PlaceHolder Structure */
};

typedef struct CWMAInputBitStream CWMAInputBitStream, *PCWMAInputBitStream;

struct CWMAInputBitStream { /* PlaceHolder Structure */
};

typedef struct _audecInitParams _audecInitParams, *P_audecInitParams;

struct _audecInitParams { /* PlaceHolder Structure */
};

typedef struct CAudioEncoderDynamicOverride CAudioEncoderDynamicOverride, *PCAudioEncoderDynamicOverride;

struct CAudioEncoderDynamicOverride { /* PlaceHolder Structure */
};

typedef enum _audecState {
} _audecState;

typedef struct _WMAEncFormatOpts _WMAEncFormatOpts, *P_WMAEncFormatOpts;

struct _WMAEncFormatOpts { /* PlaceHolder Structure */
};

typedef struct LtRtDownmix LtRtDownmix, *PLtRtDownmix;

struct LtRtDownmix { /* PlaceHolder Structure */
};

typedef struct _WMAFormatInfo _WMAFormatInfo, *P_WMAFormatInfo;

struct _WMAFormatInfo { /* PlaceHolder Structure */
};

typedef struct WMARateList_tag WMARateList_tag, *PWMARateList_tag;

struct WMARateList_tag { /* PlaceHolder Structure */
};

typedef struct _WMAFormat _WMAFormat, *P_WMAFormat;

struct _WMAFormat { /* PlaceHolder Structure */
};

typedef union SPFRAME SPFRAME, *PSPFRAME;

union SPFRAME {
};

typedef struct BufFilt BufFilt, *PBufFilt;

struct BufFilt { /* PlaceHolder Structure */
};

typedef struct LineEntry LineEntry, *PLineEntry;

struct LineEntry { /* PlaceHolder Structure */
};

typedef struct EdgeDistance EdgeDistance, *PEdgeDistance;

struct EdgeDistance { /* PlaceHolder Structure */
};

typedef struct StaticLocals StaticLocals, *PStaticLocals;

struct StaticLocals { /* PlaceHolder Structure */
};

typedef enum wheel_flags_e {
} wheel_flags_e;

typedef struct STEXSkeletalTracker STEXSkeletalTracker, *PSTEXSkeletalTracker;

struct STEXSkeletalTracker { /* PlaceHolder Structure */
};

typedef struct BodyPart BodyPart, *PBodyPart;

struct BodyPart { /* PlaceHolder Structure */
};

typedef struct CentroidTolerance CentroidTolerance, *PCentroidTolerance;

struct CentroidTolerance { /* PlaceHolder Structure */
};

typedef struct ExemplarLineTexture ExemplarLineTexture, *PExemplarLineTexture;

struct ExemplarLineTexture { /* PlaceHolder Structure */
};

typedef struct ProbabilityBlob ProbabilityBlob, *PProbabilityBlob;

struct ProbabilityBlob { /* PlaceHolder Structure */
};

typedef struct HeadDetector HeadDetector, *PHeadDetector;

struct HeadDetector { /* PlaceHolder Structure */
};

typedef struct HeadProposal HeadProposal, *PHeadProposal;

struct HeadProposal { /* PlaceHolder Structure */
};

typedef struct CSkeletalTracker CSkeletalTracker, *PCSkeletalTracker;

struct CSkeletalTracker { /* PlaceHolder Structure */
};

typedef struct ProposalEngine ProposalEngine, *PProposalEngine;

struct ProposalEngine { /* PlaceHolder Structure */
};

typedef struct CExemplar CExemplar, *PCExemplar;

struct CExemplar { /* PlaceHolder Structure */
};

typedef enum STEXCentroidType {
} STEXCentroidType;

typedef struct CTechManager CTechManager, *PCTechManager;

struct CTechManager { /* PlaceHolder Structure */
};

typedef struct GestureManager GestureManager, *PGestureManager;

struct GestureManager { /* PlaceHolder Structure */
};

typedef struct PoseGenOptions PoseGenOptions, *PPoseGenOptions;

struct PoseGenOptions { /* PlaceHolder Structure */
};

typedef struct CPoseContextImpl CPoseContextImpl, *PCPoseContextImpl;

struct CPoseContextImpl { /* PlaceHolder Structure */
};

typedef struct PackFileReader PackFileReader, *PPackFileReader;

struct PackFileReader { /* PlaceHolder Structure */
};

typedef struct RingBuffer RingBuffer, *PRingBuffer;

struct RingBuffer { /* PlaceHolder Structure */
};

typedef struct StreamReader StreamReader, *PStreamReader;

struct StreamReader { /* PlaceHolder Structure */
};

typedef struct RF_Reg_Model RF_Reg_Model, *PRF_Reg_Model;

struct RF_Reg_Model { /* PlaceHolder Structure */
};

typedef struct ClassifierData ClassifierData, *PClassifierData;

struct ClassifierData { /* PlaceHolder Structure */
};

typedef struct StrongClassifier StrongClassifier, *PStrongClassifier;

struct StrongClassifier { /* PlaceHolder Structure */
};

typedef struct MemoryReader MemoryReader, *PMemoryReader;

struct MemoryReader { /* PlaceHolder Structure */
};

typedef struct CGestureTech CGestureTech, *PCGestureTech;

struct CGestureTech { /* PlaceHolder Structure */
};

typedef struct MUSCLE_FRAME MUSCLE_FRAME, *PMUSCLE_FRAME;

struct MUSCLE_FRAME { /* PlaceHolder Structure */
};

typedef struct BigVector BigVector, *PBigVector;

struct BigVector { /* PlaceHolder Structure */
};

typedef struct MuscleCalculator MuscleCalculator, *PMuscleCalculator;

struct MuscleCalculator { /* PlaceHolder Structure */
};

typedef struct CFeaturePCA CFeaturePCA, *PCFeaturePCA;

struct CFeaturePCA { /* PlaceHolder Structure */
};

typedef struct tagBinaryTree tagBinaryTree, *PtagBinaryTree;

struct tagBinaryTree { /* PlaceHolder Structure */
};

typedef struct TechDefine TechDefine, *PTechDefine;

struct TechDefine { /* PlaceHolder Structure */
};

typedef struct RegProgress RegProgress, *PRegProgress;

struct RegProgress { /* PlaceHolder Structure */
};

typedef struct IN_IMAGE IN_IMAGE, *PIN_IMAGE;

struct IN_IMAGE { /* PlaceHolder Structure */
};

typedef struct FacePipelineDetectParts FacePipelineDetectParts, *PFacePipelineDetectParts;

struct FacePipelineDetectParts { /* PlaceHolder Structure */
};

typedef struct SampleCQueue<20,Identity::ClothesColorFeature> SampleCQueue<20,Identity::ClothesColorFeature>, *PSampleCQueue<20,Identity::ClothesColorFeature>;

struct SampleCQueue<20,Identity::ClothesColorFeature> { /* PlaceHolder Structure */
};

typedef struct FacePartsDetectionNeuralNet FacePartsDetectionNeuralNet, *PFacePartsDetectionNeuralNet;

struct FacePartsDetectionNeuralNet { /* PlaceHolder Structure */
};

typedef struct SampleCQueue<102,Identity::FaceFeature> SampleCQueue<102,Identity::FaceFeature>, *PSampleCQueue<102,Identity::FaceFeature>;

struct SampleCQueue<102,Identity::FaceFeature> { /* PlaceHolder Structure */
};

typedef struct ClothesColorFeature ClothesColorFeature, *PClothesColorFeature;

struct ClothesColorFeature { /* PlaceHolder Structure */
};

typedef struct NUIP_IDENTITY_THREAD_OPERATION_SCRATCH NUIP_IDENTITY_THREAD_OPERATION_SCRATCH, *PNUIP_IDENTITY_THREAD_OPERATION_SCRATCH;

struct NUIP_IDENTITY_THREAD_OPERATION_SCRATCH { /* PlaceHolder Structure */
};

typedef enum IdentityDescriptorMatchResult {
} IdentityDescriptorMatchResult;

typedef struct NUIP_IDENTITY_SKELETON_OPERATION_DATA NUIP_IDENTITY_SKELETON_OPERATION_DATA, *PNUIP_IDENTITY_SKELETON_OPERATION_DATA;

struct NUIP_IDENTITY_SKELETON_OPERATION_DATA { /* PlaceHolder Structure */
};

typedef struct NUIP_BIOMETRIC_ENROLLMENT NUIP_BIOMETRIC_ENROLLMENT, *PNUIP_BIOMETRIC_ENROLLMENT;

struct NUIP_BIOMETRIC_ENROLLMENT { /* PlaceHolder Structure */
};

typedef struct EnrolledBodyHeightDescriptor EnrolledBodyHeightDescriptor, *PEnrolledBodyHeightDescriptor;

struct EnrolledBodyHeightDescriptor { /* PlaceHolder Structure */
};

typedef struct IFaceDetector IFaceDetector, *PIFaceDetector;

struct IFaceDetector { /* PlaceHolder Structure */
};

typedef struct FacePartsDetectionBase FacePartsDetectionBase, *PFacePartsDetectionBase;

struct FacePartsDetectionBase { /* PlaceHolder Structure */
};

typedef struct NUIP_IDENTITY_REPORT_DATA NUIP_IDENTITY_REPORT_DATA, *PNUIP_IDENTITY_REPORT_DATA;

struct NUIP_IDENTITY_REPORT_DATA { /* PlaceHolder Structure */
};

typedef struct FaceDetectionSoftCascade FaceDetectionSoftCascade, *PFaceDetectionSoftCascade;

struct FaceDetectionSoftCascade { /* PlaceHolder Structure */
};

typedef struct SampleCDataDistFun<102,Identity::FaceFeature> SampleCDataDistFun<102,Identity::FaceFeature>, *PSampleCDataDistFun<102,Identity::FaceFeature>;

struct SampleCDataDistFun<102,Identity::FaceFeature> { /* PlaceHolder Structure */
};

typedef struct TrackedFaceDescriptor TrackedFaceDescriptor, *PTrackedFaceDescriptor;

struct TrackedFaceDescriptor { /* PlaceHolder Structure */
};

typedef struct SampleCQueue<20,Identity::FaceFeature> SampleCQueue<20,Identity::FaceFeature>, *PSampleCQueue<20,Identity::FaceFeature>;

struct SampleCQueue<20,Identity::FaceFeature> { /* PlaceHolder Structure */
};

typedef struct IdentityEnrolledDescriptor IdentityEnrolledDescriptor, *PIdentityEnrolledDescriptor;

struct IdentityEnrolledDescriptor { /* PlaceHolder Structure */
};

typedef struct NUIP_IDENTITY_PANZOOM_ARRAY NUIP_IDENTITY_PANZOOM_ARRAY, *PNUIP_IDENTITY_PANZOOM_ARRAY;

struct NUIP_IDENTITY_PANZOOM_ARRAY { /* PlaceHolder Structure */
};

typedef struct NUIP_BIOMETRIC_FIELD_METADATA NUIP_BIOMETRIC_FIELD_METADATA, *PNUIP_BIOMETRIC_FIELD_METADATA;

struct NUIP_BIOMETRIC_FIELD_METADATA { /* PlaceHolder Structure */
};

typedef struct IDebugCallback IDebugCallback, *PIDebugCallback;

struct IDebugCallback { /* PlaceHolder Structure */
};

typedef struct NUIP_BIOMETRIC_ENROLLMENT_HEADER NUIP_BIOMETRIC_ENROLLMENT_HEADER, *PNUIP_BIOMETRIC_ENROLLMENT_HEADER;

struct NUIP_BIOMETRIC_ENROLLMENT_HEADER { /* PlaceHolder Structure */
};

typedef struct NUIP_IDENTITY_VOLATILE_DATA NUIP_IDENTITY_VOLATILE_DATA, *PNUIP_IDENTITY_VOLATILE_DATA;

struct NUIP_IDENTITY_VOLATILE_DATA { /* PlaceHolder Structure */
};

typedef struct IdentityTrackedDescriptor IdentityTrackedDescriptor, *PIdentityTrackedDescriptor;

struct IdentityTrackedDescriptor { /* PlaceHolder Structure */
};

typedef struct SampleCDataDistFun<500,Identity::BiometricFaceFeature> SampleCDataDistFun<500,Identity::BiometricFaceFeature>, *PSampleCDataDistFun<500,Identity::BiometricFaceFeature>;

struct SampleCDataDistFun<500,Identity::BiometricFaceFeature> { /* PlaceHolder Structure */
};

typedef struct FaceFeature FaceFeature, *PFaceFeature;

struct FaceFeature { /* PlaceHolder Structure */
};

typedef struct SampleCQueue<500,Identity::BiometricFaceFeature> SampleCQueue<500,Identity::BiometricFaceFeature>, *PSampleCQueue<500,Identity::BiometricFaceFeature>;

struct SampleCQueue<500,Identity::BiometricFaceFeature> { /* PlaceHolder Structure */
};

typedef struct NUIP_IDENTITY_SESSION_CACHE NUIP_IDENTITY_SESSION_CACHE, *PNUIP_IDENTITY_SESSION_CACHE;

struct NUIP_IDENTITY_SESSION_CACHE { /* PlaceHolder Structure */
};

typedef struct Face Face, *PFace;

struct Face { /* PlaceHolder Structure */
};

typedef struct BiometricFaceFeature BiometricFaceFeature, *PBiometricFaceFeature;

struct BiometricFaceFeature { /* PlaceHolder Structure */
};

typedef struct IdentityRuntimeState IdentityRuntimeState, *PIdentityRuntimeState;

struct IdentityRuntimeState { /* PlaceHolder Structure */
};

typedef struct EnrolledFaceDescriptor EnrolledFaceDescriptor, *PEnrolledFaceDescriptor;

struct EnrolledFaceDescriptor { /* PlaceHolder Structure */
};

typedef struct NUIP_IDENTITY_QUALITY_FLAG_HISTORY NUIP_IDENTITY_QUALITY_FLAG_HISTORY, *PNUIP_IDENTITY_QUALITY_FLAG_HISTORY;

struct NUIP_IDENTITY_QUALITY_FLAG_HISTORY { /* PlaceHolder Structure */
};

typedef struct Classifier Classifier, *PClassifier;

struct Classifier { /* PlaceHolder Structure */
};

typedef struct TrackedBodyHeightDescriptor TrackedBodyHeightDescriptor, *PTrackedBodyHeightDescriptor;

struct TrackedBodyHeightDescriptor { /* PlaceHolder Structure */
};

typedef struct IFaceRepresentor IFaceRepresentor, *PIFaceRepresentor;

struct IFaceRepresentor { /* PlaceHolder Structure */
};

typedef struct tagClassifierDataHeader tagClassifierDataHeader, *PtagClassifierDataHeader;

struct tagClassifierDataHeader { /* PlaceHolder Structure */
};

typedef struct MostSpreadSampleSelector MostSpreadSampleSelector, *PMostSpreadSampleSelector;

struct MostSpreadSampleSelector { /* PlaceHolder Structure */
};

typedef struct _NUIP_IDENTITY_FRAME_METADATA _NUIP_IDENTITY_FRAME_METADATA, *P_NUIP_IDENTITY_FRAME_METADATA;

struct _NUIP_IDENTITY_FRAME_METADATA { /* PlaceHolder Structure */
};

typedef struct SampleCData<10,Identity::ClothesColorFeature> SampleCData<10,Identity::ClothesColorFeature>, *PSampleCData<10,Identity::ClothesColorFeature>;

struct SampleCData<10,Identity::ClothesColorFeature> { /* PlaceHolder Structure */
};

typedef struct NUIP_IDENTITY_QUALITY_FLAG_CONFIG NUIP_IDENTITY_QUALITY_FLAG_CONFIG, *PNUIP_IDENTITY_QUALITY_FLAG_CONFIG;

struct NUIP_IDENTITY_QUALITY_FLAG_CONFIG { /* PlaceHolder Structure */
};

typedef struct FacialDataUploader FacialDataUploader, *PFacialDataUploader;

struct FacialDataUploader { /* PlaceHolder Structure */
};

typedef struct DETECTOR DETECTOR, *PDETECTOR;

struct DETECTOR { /* PlaceHolder Structure */
};

typedef struct CNeuralNet CNeuralNet, *PCNeuralNet;

struct CNeuralNet { /* PlaceHolder Structure */
};

typedef enum IdentityFeatureDescriptorType {
} IdentityFeatureDescriptorType;

typedef struct FacePipelineDetect FacePipelineDetect, *PFacePipelineDetect;

struct FacePipelineDetect { /* PlaceHolder Structure */
};

typedef struct FaceDetectionBase FaceDetectionBase, *PFaceDetectionBase;

struct FaceDetectionBase { /* PlaceHolder Structure */
};

typedef struct SampleCData<500,Identity::BiometricFaceFeature> SampleCData<500,Identity::BiometricFaceFeature>, *PSampleCData<500,Identity::BiometricFaceFeature>;

struct SampleCData<500,Identity::BiometricFaceFeature> { /* PlaceHolder Structure */
};

typedef struct C1dKernel C1dKernel, *PC1dKernel;

struct C1dKernel { /* PlaceHolder Structure */
};

typedef enum ExtendMode {
} ExtendMode;

typedef struct CTypedImg<unsigned_char> CTypedImg<unsigned_char>, *PCTypedImg<unsigned_char>;

struct CTypedImg<unsigned_char> { /* PlaceHolder Structure */
};

typedef struct CObj CObj, *PCObj;

struct CObj { /* PlaceHolder Structure */
};

typedef struct CSeparableFilter2<unsigned_char,float> CSeparableFilter2<unsigned_char,float>, *PCSeparableFilter2<unsigned_char,float>;

struct CSeparableFilter2<unsigned_char,float> { /* PlaceHolder Structure */
};

typedef struct CRect CRect, *PCRect;

struct CRect { /* PlaceHolder Structure */
};

typedef struct vector<Identity::vt::C1dKernel,&void*___cdecl_memmove(void*,void_const*,unsigned_int),0> vector<Identity::vt::C1dKernel,&void*___cdecl_memmove(void*,void_const*,unsigned_int),0>, *Pvector<Identity::vt::C1dKernel,&void*___cdecl_memmove(void*,void_const*,unsigned_int),0>;

struct vector<Identity::vt::C1dKernel,&void*___cdecl_memmove(void*,void_const*,unsigned_int),0> { /* PlaceHolder Structure */
};

typedef struct CTypedImg<float> CTypedImg<float>, *PCTypedImg<float>;

struct CTypedImg<float> { /* PlaceHolder Structure */
};

typedef struct CMemShare CMemShare, *PCMemShare;

struct CMemShare { /* PlaceHolder Structure */
};

typedef struct C1dKernelSet C1dKernelSet, *PC1dKernelSet;

struct C1dKernelSet { /* PlaceHolder Structure */
};

typedef struct CImg CImg, *PCImg;

struct CImg { /* PlaceHolder Structure */
};

typedef struct _SFilterData _SFilterData, *P_SFilterData;

struct _SFilterData { /* PlaceHolder Structure */
};

typedef struct CAudioClip CAudioClip, *PCAudioClip;

struct CAudioClip { /* PlaceHolder Structure */
};

typedef struct CAudioFilter CAudioFilter, *PCAudioFilter;

struct CAudioFilter { /* PlaceHolder Structure */
};

typedef struct CAudioFilterMatrixMix CAudioFilterMatrixMix, *PCAudioFilterMatrixMix;

struct CAudioFilterMatrixMix { /* PlaceHolder Structure */
};

typedef struct CAudioADPCM CAudioADPCM, *PCAudioADPCM;

struct CAudioADPCM { /* PlaceHolder Structure */
};

typedef struct CAudioSRC CAudioSRC, *PCAudioSRC;

struct CAudioSRC { /* PlaceHolder Structure */
};

typedef struct exception exception, *Pexception;

struct exception { /* PlaceHolder Structure */
};

typedef struct bad_alloc bad_alloc, *Pbad_alloc;

struct bad_alloc { /* PlaceHolder Structure */
};

typedef struct length_error length_error, *Plength_error;

struct length_error { /* PlaceHolder Structure */
};

typedef struct random_access_iterator_tag random_access_iterator_tag, *Prandom_access_iterator_tag;

struct random_access_iterator_tag { /* PlaceHolder Structure */
};

typedef struct logic_error logic_error, *Plogic_error;

struct logic_error { /* PlaceHolder Structure */
};

typedef struct Outlines Outlines, *POutlines;

struct Outlines { /* PlaceHolder Structure */
};

typedef struct iterator iterator, *Piterator;

struct iterator { /* PlaceHolder Structure */
};

typedef struct poly_verts poly_verts, *Ppoly_verts;

struct poly_verts { /* PlaceHolder Structure */
};

typedef struct bdMemoryChainElement bdMemoryChainElement, *PbdMemoryChainElement;

struct bdMemoryChainElement { /* PlaceHolder Structure */
};

typedef struct CRTCurrentMemoryTracker CRTCurrentMemoryTracker, *PCRTCurrentMemoryTracker;

struct CRTCurrentMemoryTracker { /* PlaceHolder Structure */
};

typedef struct Edram Edram, *PEdram;

struct Edram { /* PlaceHolder Structure */
};

typedef struct StringWithList<D3D::CRTUniqueNameDimensionsInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> StringWithList<D3D::CRTUniqueNameDimensionsInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>, *PStringWithList<D3D::CRTUniqueNameDimensionsInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>;

struct StringWithList<D3D::CRTUniqueNameDimensionsInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> { /* PlaceHolder Structure */
};

typedef struct NonSnoopedWriteBacks NonSnoopedWriteBacks, *PNonSnoopedWriteBacks;

struct NonSnoopedWriteBacks { /* PlaceHolder Structure */
};

typedef struct CPixelShaderHashEntry CPixelShaderHashEntry, *PCPixelShaderHashEntry;

struct CPixelShaderHashEntry { /* PlaceHolder Structure */
};

typedef struct TimingMarker TimingMarker, *PTimingMarker;

struct TimingMarker { /* PlaceHolder Structure */
};

typedef struct CXpsGlobal CXpsGlobal, *PCXpsGlobal;

struct CXpsGlobal { /* PlaceHolder Structure */
};

typedef struct CTSSortedList<D3D::CVertexShaderHashEntry,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> CTSSortedList<D3D::CVertexShaderHashEntry,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>, *PCTSSortedList<D3D::CVertexShaderHashEntry,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>;

struct CTSSortedList<D3D::CVertexShaderHashEntry,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> { /* PlaceHolder Structure */
};

typedef struct RTUnusedTextureInfo RTUnusedTextureInfo, *PRTUnusedTextureInfo;

struct RTUnusedTextureInfo { /* PlaceHolder Structure */
};

typedef struct CCapture CCapture, *PCCapture;

struct CCapture { /* PlaceHolder Structure */
};

typedef struct CCommandBuffer CCommandBuffer, *PCCommandBuffer;

struct CCommandBuffer { /* PlaceHolder Structure */
};

typedef struct ALUNode ALUNode, *PALUNode;

struct ALUNode { /* PlaceHolder Structure */
};

typedef struct StringWithList<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> StringWithList<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>, *PStringWithList<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>;

struct StringWithList<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> { /* PlaceHolder Structure */
};

typedef struct CRingAllocList CRingAllocList, *PCRingAllocList;

struct CRingAllocList { /* PlaceHolder Structure */
};

typedef struct TagDescription TagDescription, *PTagDescription;

struct TagDescription { /* PlaceHolder Structure */
};

typedef struct RecycleQueue<D3D::RTPerfCounterMipResultsDescription,&void___cdecl_D3D::RTDebugMemFree(void*)> RecycleQueue<D3D::RTPerfCounterMipResultsDescription,&void___cdecl_D3D::RTDebugMemFree(void*)>, *PRecycleQueue<D3D::RTPerfCounterMipResultsDescription,&void___cdecl_D3D::RTDebugMemFree(void*)>;

struct RecycleQueue<D3D::RTPerfCounterMipResultsDescription,&void___cdecl_D3D::RTDebugMemFree(void*)> { /* PlaceHolder Structure */
};

typedef struct D3DFastVector<D3D::CCapture::HashMap::ENTRY,&public:_static_void*___cdecl_D3D::CCapture::HashMap::HashMemAlloc(unsigned_long),&public:_static_void___cdecl_D3D::CCapture::HashMap::HashMemFree(void*)> D3DFastVector<D3D::CCapture::HashMap::ENTRY,&public:_static_void*___cdecl_D3D::CCapture::HashMap::HashMemAlloc(unsigned_long),&public:_static_void___cdecl_D3D::CCapture::HashMap::HashMemFree(void*)>, *PD3DFastVector<D3D::CCapture::HashMap::ENTRY,&public:_static_void*___cdecl_D3D::CCapture::HashMap::HashMemAlloc(unsigned_long),&public:_static_void___cdecl_D3D::CCapture::HashMap::HashMemFree(void*)>;

struct D3DFastVector<D3D::CCapture::HashMap::ENTRY,&public:_static_void*___cdecl_D3D::CCapture::HashMap::HashMemAlloc(unsigned_long),&public:_static_void___cdecl_D3D::CCapture::HashMap::HashMemFree(void*)> { /* PlaceHolder Structure */
};

typedef struct HACKED_VARIATION_LIST HACKED_VARIATION_LIST, *PHACKED_VARIATION_LIST;

struct HACKED_VARIATION_LIST { /* PlaceHolder Structure */
};

typedef struct RTGracefulShutdownThreadScoped RTGracefulShutdownThreadScoped, *PRTGracefulShutdownThreadScoped;

struct RTGracefulShutdownThreadScoped { /* PlaceHolder Structure */
};

typedef struct CVertexShaderHashEntry CVertexShaderHashEntry, *PCVertexShaderHashEntry;

struct CVertexShaderHashEntry { /* PlaceHolder Structure */
};

typedef struct RTRareInstructionInfo RTRareInstructionInfo, *PRTRareInstructionInfo;

struct RTRareInstructionInfo { /* PlaceHolder Structure */
};

typedef struct SHADER_REHACKING_INFO SHADER_REHACKING_INFO, *PSHADER_REHACKING_INFO;

struct SHADER_REHACKING_INFO { /* PlaceHolder Structure */
};

typedef struct CDevice CDevice, *PCDevice;

struct CDevice { /* PlaceHolder Structure */
};

typedef struct RecycleQueue<D3D::RTPerfCounterMipResultsBuffer,&void___cdecl_D3D::RTMemFreePhysicalReadWrite(void*)> RecycleQueue<D3D::RTPerfCounterMipResultsBuffer,&void___cdecl_D3D::RTMemFreePhysicalReadWrite(void*)>, *PRecycleQueue<D3D::RTPerfCounterMipResultsBuffer,&void___cdecl_D3D::RTMemFreePhysicalReadWrite(void*)>;

struct RecycleQueue<D3D::RTPerfCounterMipResultsBuffer,&void___cdecl_D3D::RTMemFreePhysicalReadWrite(void*)> { /* PlaceHolder Structure */
};

typedef struct CRTUniqueNameDimensionsInfo CRTUniqueNameDimensionsInfo, *PCRTUniqueNameDimensionsInfo;

struct CRTUniqueNameDimensionsInfo { /* PlaceHolder Structure */
};

typedef struct AutoCriticalSection AutoCriticalSection, *PAutoCriticalSection;

struct AutoCriticalSection { /* PlaceHolder Structure */
};

typedef struct CShaderHacker CShaderHacker, *PCShaderHacker;

struct CShaderHacker { /* PlaceHolder Structure */
};

typedef struct D3DFastVector<unsigned_long,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> D3DFastVector<unsigned_long,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>, *PD3DFastVector<unsigned_long,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>;

struct D3DFastVector<unsigned_long,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> { /* PlaceHolder Structure */
};

typedef struct RTPM4Chunk RTPM4Chunk, *PRTPM4Chunk;

struct RTPM4Chunk { /* PlaceHolder Structure */
};

typedef struct Hang Hang, *PHang;

struct Hang { /* PlaceHolder Structure */
};

typedef struct GPUTimingMarkerSmall GPUTimingMarkerSmall, *PGPUTimingMarkerSmall;

struct GPUTimingMarkerSmall { /* PlaceHolder Structure */
};

typedef struct RTRelevantTextureFields RTRelevantTextureFields, *PRTRelevantTextureFields;

struct RTRelevantTextureFields { /* PlaceHolder Structure */
};

typedef struct SHADER_REGISTER SHADER_REGISTER, *PSHADER_REGISTER;

struct SHADER_REGISTER { /* PlaceHolder Structure */
};

typedef enum EShaderRegisterType {
} EShaderRegisterType;

typedef struct CVertexShader CVertexShader, *PCVertexShader;

struct CVertexShader { /* PlaceHolder Structure */
};

typedef union SHADER_REGISTER.conflict SHADER_REGISTER.conflict, *PSHADER_REGISTER.conflict;

union SHADER_REGISTER.conflict {
};

typedef enum HackFailureReason {
} HackFailureReason;

typedef struct RTBasicTextureInfo RTBasicTextureInfo, *PRTBasicTextureInfo;

struct RTBasicTextureInfo { /* PlaceHolder Structure */
};

typedef struct FlowNode FlowNode, *PFlowNode;

struct FlowNode { /* PlaceHolder Structure */
};

typedef struct HACKED_SHADER_VARIATION HACKED_SHADER_VARIATION, *PHACKED_SHADER_VARIATION;

struct HACKED_SHADER_VARIATION { /* PlaceHolder Structure */
};

typedef struct GraphMicrocodeBuilder GraphMicrocodeBuilder, *PGraphMicrocodeBuilder;

struct GraphMicrocodeBuilder { /* PlaceHolder Structure */
};

typedef struct CRTGlobalData CRTGlobalData, *PCRTGlobalData;

struct CRTGlobalData { /* PlaceHolder Structure */
};

typedef struct CRTTextureTracker CRTTextureTracker, *PCRTTextureTracker;

struct CRTTextureTracker { /* PlaceHolder Structure */
};

typedef enum CleanupResult {
} CleanupResult;

typedef struct LazyDescription LazyDescription, *PLazyDescription;

struct LazyDescription { /* PlaceHolder Structure */
};

typedef struct CVertexDeclaration CVertexDeclaration, *PCVertexDeclaration;

struct CVertexDeclaration { /* PlaceHolder Structure */
};

typedef struct CRTCommandBufferHacker CRTCommandBufferHacker, *PCRTCommandBufferHacker;

struct CRTCommandBufferHacker { /* PlaceHolder Structure */
};

typedef struct QueueRecord_YieldPointParams QueueRecord_YieldPointParams, *PQueueRecord_YieldPointParams;

struct QueueRecord_YieldPointParams { /* PlaceHolder Structure */
};

typedef struct CRTPM4RingManager CRTPM4RingManager, *PCRTPM4RingManager;

struct CRTPM4RingManager { /* PlaceHolder Structure */
};

typedef struct RingAllocChunk RingAllocChunk, *PRingAllocChunk;

struct RingAllocChunk { /* PlaceHolder Structure */
};

typedef struct WorkerState WorkerState, *PWorkerState;

struct WorkerState { /* PlaceHolder Structure */
};

typedef struct RTShadowState RTShadowState, *PRTShadowState;

struct RTShadowState { /* PlaceHolder Structure */
};

typedef struct CXpsQueryPatchListChunk CXpsQueryPatchListChunk, *PCXpsQueryPatchListChunk;

struct CXpsQueryPatchListChunk { /* PlaceHolder Structure */
};

typedef struct CPixelShader CPixelShader, *PCPixelShader;

struct CPixelShader { /* PlaceHolder Structure */
};

typedef enum ERTWorkerCollectorCommands {
} ERTWorkerCollectorCommands;

typedef struct HACKED_VARIATION_LIST2 HACKED_VARIATION_LIST2, *PHACKED_VARIATION_LIST2;

struct HACKED_VARIATION_LIST2 { /* PlaceHolder Structure */
};

typedef struct CFullCapture CFullCapture, *PCFullCapture;

struct CFullCapture { /* PlaceHolder Structure */
};

typedef struct CTSSortedList<D3D::StringWithList<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> CTSSortedList<D3D::StringWithList<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>, *PCTSSortedList<D3D::StringWithList<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>;

struct CTSSortedList<D3D::StringWithList<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> { /* PlaceHolder Structure */
};

typedef enum ERareInstruction {
} ERareInstruction;

typedef struct CTSSortedList<D3D::StringWithList<D3D::CRTUniqueNameDimensionsInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> CTSSortedList<D3D::StringWithList<D3D::CRTUniqueNameDimensionsInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>, *PCTSSortedList<D3D::StringWithList<D3D::CRTUniqueNameDimensionsInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>;

struct CTSSortedList<D3D::StringWithList<D3D::CRTUniqueNameDimensionsInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>,unsigned___int64,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> { /* PlaceHolder Structure */
};

typedef struct CStringHashOfLists<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> CStringHashOfLists<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>, *PCStringHashOfLists<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)>;

struct CStringHashOfLists<D3D::RTUnusedTextureInfo,&void*___cdecl_D3D::RTDebugMemAlloc(unsigned_long),&void___cdecl_D3D::RTDebugMemFree(void*)> { /* PlaceHolder Structure */
};

typedef struct CRTResultsTracker CRTResultsTracker, *PCRTResultsTracker;

struct CRTResultsTracker { /* PlaceHolder Structure */
};

typedef struct CTBitSet<128> CTBitSet<128>, *PCTBitSet<128>;

struct CTBitSet<128> { /* PlaceHolder Structure */
};

typedef struct CTBitSet<16> CTBitSet<16>, *PCTBitSet<16>;

struct CTBitSet<16> { /* PlaceHolder Structure */
};

typedef struct CTBitSet<256> CTBitSet<256>, *PCTBitSet<256>;

struct CTBitSet<256> { /* PlaceHolder Structure */
};

typedef struct CClassForInsertingPerFetchStuff CClassForInsertingPerFetchStuff, *PCClassForInsertingPerFetchStuff;

struct CClassForInsertingPerFetchStuff { /* PlaceHolder Structure */
};

typedef struct bdQoSProbeEntryWrapper bdQoSProbeEntryWrapper, *PbdQoSProbeEntryWrapper;

struct bdQoSProbeEntryWrapper { /* PlaceHolder Structure */
};

typedef struct FreeCmd FreeCmd, *PFreeCmd;

struct FreeCmd { /* PlaceHolder Structure */
};

typedef struct CMemoryTracker CMemoryTracker, *PCMemoryTracker;

struct CMemoryTracker { /* PlaceHolder Structure */
};

typedef struct CXMemMemoryManager CXMemMemoryManager, *PCXMemMemoryManager;

struct CXMemMemoryManager { /* PlaceHolder Structure */
};

typedef struct NUIP_CHUNK NUIP_CHUNK, *PNUIP_CHUNK;

struct NUIP_CHUNK { /* PlaceHolder Structure */
};

typedef struct _SESSION_CACHE_STATE _SESSION_CACHE_STATE, *P_SESSION_CACHE_STATE;

struct _SESSION_CACHE_STATE { /* PlaceHolder Structure */
};

typedef struct CX2Voice CX2Voice, *PCX2Voice;

struct CX2Voice { /* PlaceHolder Structure */
};

typedef struct CLeapBufferPool CLeapBufferPool, *PCLeapBufferPool;

struct CLeapBufferPool { /* PlaceHolder Structure */
};

typedef struct CX2SourceVoice CX2SourceVoice, *PCX2SourceVoice;

struct CX2SourceVoice { /* PlaceHolder Structure */
};

typedef struct CX2SubmixVoice CX2SubmixVoice, *PCX2SubmixVoice;

struct CX2SubmixVoice { /* PlaceHolder Structure */
};

typedef struct CX2SourceVoiceXMA CX2SourceVoiceXMA, *PCX2SourceVoiceXMA;

struct CX2SourceVoiceXMA { /* PlaceHolder Structure */
};

typedef struct CX2SourceVoiceWMA CX2SourceVoiceWMA, *PCX2SourceVoiceWMA;

struct CX2SourceVoiceWMA { /* PlaceHolder Structure */
};

typedef struct CPhysicalMemoryPool CPhysicalMemoryPool, *PCPhysicalMemoryPool;

struct CPhysicalMemoryPool { /* PlaceHolder Structure */
};

typedef struct CX2EffectChain CX2EffectChain, *PCX2EffectChain;

struct CX2EffectChain { /* PlaceHolder Structure */
};

typedef struct CX2OutputVoice CX2OutputVoice, *PCX2OutputVoice;

struct CX2OutputVoice { /* PlaceHolder Structure */
};

typedef struct CX2Engine CX2Engine, *PCX2Engine;

struct CX2Engine { /* PlaceHolder Structure */
};

typedef struct CLeapBuffer CLeapBuffer, *PCLeapBuffer;

struct CLeapBuffer { /* PlaceHolder Structure */
};

typedef struct CMixMatrix CMixMatrix, *PCMixMatrix;

struct CMixMatrix { /* PlaceHolder Structure */
};

typedef struct CompletedXmaBuffer CompletedXmaBuffer, *PCompletedXmaBuffer;

struct CompletedXmaBuffer { /* PlaceHolder Structure */
};

typedef struct CVoiceSend CVoiceSend, *PCVoiceSend;

struct CVoiceSend { /* PlaceHolder Structure */
};

typedef struct SubmixStage SubmixStage, *PSubmixStage;

struct SubmixStage { /* PlaceHolder Structure */
};

typedef struct SWMABufferParameters SWMABufferParameters, *PSWMABufferParameters;

struct SWMABufferParameters { /* PlaceHolder Structure */
};

typedef struct DeferredStartStopInfo DeferredStartStopInfo, *PDeferredStartStopInfo;

struct DeferredStartStopInfo { /* PlaceHolder Structure */
};

typedef struct bdGapAckBlock bdGapAckBlock, *PbdGapAckBlock;

struct bdGapAckBlock { /* PlaceHolder Structure */
};

typedef struct t_decoder_context t_decoder_context, *Pt_decoder_context;

struct t_decoder_context { /* PlaceHolder Structure */
};

typedef struct Debugger Debugger, *PDebugger;

struct Debugger { /* PlaceHolder Structure */
};

typedef struct ChunkHeader ChunkHeader, *PChunkHeader;

struct ChunkHeader { /* PlaceHolder Structure */
};

typedef struct StringCache StringCache, *PStringCache;

struct StringCache { /* PlaceHolder Structure */
};

typedef struct InternString InternString, *PInternString;

struct InternString { /* PlaceHolder Structure */
};

typedef struct cclosure cclosure, *Pcclosure;

struct cclosure { /* PlaceHolder Structure */
};

typedef struct HashTable HashTable, *PHashTable;

struct HashTable { /* PlaceHolder Structure */
};

typedef struct Visitor Visitor, *PVisitor;

struct Visitor { /* PlaceHolder Structure */
};

typedef struct CallStack CallStack, *PCallStack;

struct CallStack { /* PlaceHolder Structure */
};

typedef struct netTransport netTransport, *PnetTransport;

struct netTransport { /* PlaceHolder Structure */
};

typedef struct NetworkDebugger NetworkDebugger, *PNetworkDebugger;

struct NetworkDebugger { /* PlaceHolder Structure */
};

typedef struct BytecodeWriter BytecodeWriter, *PBytecodeWriter;

struct BytecodeWriter { /* PlaceHolder Structure */
};

typedef struct RuntimeProfileScoper RuntimeProfileScoper, *PRuntimeProfileScoper;

struct RuntimeProfileScoper { /* PlaceHolder Structure */
};

typedef struct HksOpcodeDesc HksOpcodeDesc, *PHksOpcodeDesc;

struct HksOpcodeDesc { /* PlaceHolder Structure */
};

typedef struct DebugInstance DebugInstance, *PDebugInstance;

struct DebugInstance { /* PlaceHolder Structure */
};

typedef struct StringTable StringTable, *PStringTable;

struct StringTable { /* PlaceHolder Structure */
};

typedef struct SimpleCompilerState SimpleCompilerState, *PSimpleCompilerState;

struct SimpleCompilerState { /* PlaceHolder Structure */
};

typedef struct CompilerStateInterface CompilerStateInterface, *PCompilerStateInterface;

struct CompilerStateInterface { /* PlaceHolder Structure */
};

typedef struct HksClosure HksClosure, *PHksClosure;

struct HksClosure { /* PlaceHolder Structure */
};

typedef struct CompilerParseAcceptor CompilerParseAcceptor, *PCompilerParseAcceptor;

struct CompilerParseAcceptor { /* PlaceHolder Structure */
};

typedef struct Method Method, *PMethod;

struct Method { /* PlaceHolder Structure */
};

typedef struct BytecodeReader BytecodeReader, *PBytecodeReader;

struct BytecodeReader { /* PlaceHolder Structure */
};

typedef struct ChunkVisitor ChunkVisitor, *PChunkVisitor;

struct ChunkVisitor { /* PlaceHolder Structure */
};

typedef struct ReachableChunksAreValid ReachableChunksAreValid, *PReachableChunksAreValid;

struct ReachableChunksAreValid { /* PlaceHolder Structure */
};

typedef struct CodeGenerator CodeGenerator, *PCodeGenerator;

struct CodeGenerator { /* PlaceHolder Structure */
};

typedef struct MemoryManager MemoryManager, *PMemoryManager;

struct MemoryManager { /* PlaceHolder Structure */
};

typedef struct netTransportTCPIP netTransportTCPIP, *PnetTransportTCPIP;

struct netTransportTCPIP { /* PlaceHolder Structure */
};

typedef struct IProfiler IProfiler, *PIProfiler;

struct IProfiler { /* PlaceHolder Structure */
};

typedef struct FrequencyProfiler FrequencyProfiler, *PFrequencyProfiler;

struct FrequencyProfiler { /* PlaceHolder Structure */
};

typedef struct MemoryAllocationsByType MemoryAllocationsByType, *PMemoryAllocationsByType;

struct MemoryAllocationsByType { /* PlaceHolder Structure */
};

typedef struct GettableProfiler GettableProfiler, *PGettableProfiler;

struct GettableProfiler { /* PlaceHolder Structure */
};

typedef struct BreakpointList BreakpointList, *PBreakpointList;

struct BreakpointList { /* PlaceHolder Structure */
};

typedef enum AllocTypes {
} AllocTypes;

typedef struct Preprocessor Preprocessor, *PPreprocessor;

struct Preprocessor { /* PlaceHolder Structure */
};

typedef struct HeapVisualizer HeapVisualizer, *PHeapVisualizer;

struct HeapVisualizer { /* PlaceHolder Structure */
};

typedef struct GarbageCollector GarbageCollector, *PGarbageCollector;

struct GarbageCollector { /* PlaceHolder Structure */
};

typedef struct TokenData TokenData, *PTokenData;

struct TokenData { /* PlaceHolder Structure */
};

typedef struct ProfilerInstance ProfilerInstance, *PProfilerInstance;

struct ProfilerInstance { /* PlaceHolder Structure */
};

typedef struct ProfilerDbgMessage ProfilerDbgMessage, *PProfilerDbgMessage;

struct ProfilerDbgMessage { /* PlaceHolder Structure */
};

typedef struct Reader Reader, *PReader;

struct Reader { /* PlaceHolder Structure */
};

typedef struct GeneralDebugMessage GeneralDebugMessage, *PGeneralDebugMessage;

struct GeneralDebugMessage { /* PlaceHolder Structure */
};

typedef struct DbgMessage DbgMessage, *PDbgMessage;

struct DbgMessage { /* PlaceHolder Structure */
};

typedef struct MethodVector MethodVector, *PMethodVector;

struct MethodVector { /* PlaceHolder Structure */
};

typedef enum scriptProfilerFunctionType {
} scriptProfilerFunctionType;

typedef struct PreprocessorStateProxy PreprocessorStateProxy, *PPreprocessorStateProxy;

struct PreprocessorStateProxy { /* PlaceHolder Structure */
};

typedef enum ActionType {
} ActionType;

typedef struct OperatorPriorityDesc OperatorPriorityDesc, *POperatorPriorityDesc;

struct OperatorPriorityDesc { /* PlaceHolder Structure */
};

typedef struct FrontalFaceDetection FrontalFaceDetection, *PFrontalFaceDetection;

struct FrontalFaceDetection { /* PlaceHolder Structure */
};

typedef struct SCORED_RECT SCORED_RECT, *PSCORED_RECT;

struct SCORED_RECT { /* PlaceHolder Structure */
};

typedef struct DATABASE DATABASE, *PDATABASE;

struct DATABASE { /* PlaceHolder Structure */
};

typedef struct MERGERECT MERGERECT, *PMERGERECT;

struct MERGERECT { /* PlaceHolder Structure */
};

typedef struct LBP_Config LBP_Config, *PLBP_Config;

struct LBP_Config { /* PlaceHolder Structure */
};

typedef enum WaveFmtSize {
} WaveFmtSize;

typedef struct CSWFilter CSWFilter, *PCSWFilter;

struct CSWFilter { /* PlaceHolder Structure */
};

typedef enum SystemNotification {
} SystemNotification;

typedef struct CBuffer CBuffer, *PCBuffer;

struct CBuffer { /* PlaceHolder Structure */
};

typedef struct CGraphManager CGraphManager, *PCGraphManager;

struct CGraphManager { /* PlaceHolder Structure */
};

typedef struct COutputSkin COutputSkin, *PCOutputSkin;

struct COutputSkin { /* PlaceHolder Structure */
};

typedef struct CRendererConnection CRendererConnection, *PCRendererConnection;

struct CRendererConnection { /* PlaceHolder Structure */
};

typedef struct Command Command, *PCommand;

struct Command { /* PlaceHolder Structure */
};

typedef struct IGraphNode IGraphNode, *PIGraphNode;

struct IGraphNode { /* PlaceHolder Structure */
};

typedef struct IObjectStore IObjectStore, *PIObjectStore;

struct IObjectStore { /* PlaceHolder Structure */
};

typedef struct CAudioOutput CAudioOutput, *PCAudioOutput;

struct CAudioOutput { /* PlaceHolder Structure */
};

typedef struct CSWOutput CSWOutput, *PCSWOutput;

struct CSWOutput { /* PlaceHolder Structure */
};

typedef struct CFilterSkin CFilterSkin, *PCFilterSkin;

struct CFilterSkin { /* PlaceHolder Structure */
};

typedef struct CXboxRendererConnection CXboxRendererConnection, *PCXboxRendererConnection;

struct CXboxRendererConnection { /* PlaceHolder Structure */
};

typedef struct CBaseSWFilter CBaseSWFilter, *PCBaseSWFilter;

struct CBaseSWFilter { /* PlaceHolder Structure */
};

typedef struct CVoiceSkin CVoiceSkin, *PCVoiceSkin;

struct CVoiceSkin { /* PlaceHolder Structure */
};

typedef struct CBufferManager CBufferManager, *PCBufferManager;

struct CBufferManager { /* PlaceHolder Structure */
};

typedef struct CSWVoice CSWVoice, *PCSWVoice;

struct CSWVoice { /* PlaceHolder Structure */
};

typedef struct CLeapSystem CLeapSystem, *PCLeapSystem;

struct CLeapSystem { /* PlaceHolder Structure */
};

typedef struct CBaseSkin CBaseSkin, *PCBaseSkin;

struct CBaseSkin { /* PlaceHolder Structure */
};

typedef struct CCommandManager CCommandManager, *PCCommandManager;

struct CCommandManager { /* PlaceHolder Structure */
};

typedef struct LUIPool<LUI::LUIAnimationState,3648,3648> LUIPool<LUI::LUIAnimationState,3648,3648>, *PLUIPool<LUI::LUIAnimationState,3648,3648>;

struct LUIPool<LUI::LUIAnimationState,3648,3648> { /* PlaceHolder Structure */
};

typedef struct LUIElement LUIElement, *PLUIElement;

struct LUIElement { /* PlaceHolder Structure */
};

typedef struct LUIPool<LUI::LUIAnimationState,0,3648> LUIPool<LUI::LUIAnimationState,0,3648>, *PLUIPool<LUI::LUIAnimationState,0,3648>;

struct LUIPool<LUI::LUIAnimationState,0,3648> { /* PlaceHolder Structure */
};

typedef struct RootData RootData, *PRootData;

struct RootData { /* PlaceHolder Structure */
};

typedef struct LUIPool<LUI::LUIElement,3072,3072> LUIPool<LUI::LUIElement,3072,3072>, *PLUIPool<LUI::LUIElement,3072,3072>;

struct LUIPool<LUI::LUIElement,3072,3072> { /* PlaceHolder Structure */
};

typedef struct LUIPool<LUI::LUIElement,0,3072> LUIPool<LUI::LUIElement,0,3072>, *PLUIPool<LUI::LUIElement,0,3072>;

struct LUIPool<LUI::LUIElement,0,3072> { /* PlaceHolder Structure */
};

typedef struct OpenedMenuData OpenedMenuData, *POpenedMenuData;

struct OpenedMenuData { /* PlaceHolder Structure */
};

typedef struct TiltControl TiltControl, *PTiltControl;

struct TiltControl { /* PlaceHolder Structure */
};

typedef struct _ISLAND _ISLAND, *P_ISLAND;

struct _ISLAND { /* PlaceHolder Structure */
};

typedef struct ColorDepthAndRegistration ColorDepthAndRegistration, *PColorDepthAndRegistration;

struct ColorDepthAndRegistration { /* PlaceHolder Structure */
};

typedef struct DepthInterpreter DepthInterpreter, *PDepthInterpreter;

struct DepthInterpreter { /* PlaceHolder Structure */
};

typedef struct DepthSampler DepthSampler, *PDepthSampler;

struct DepthSampler { /* PlaceHolder Structure */
};

typedef struct ProposalStats ProposalStats, *PProposalStats;

struct ProposalStats { /* PlaceHolder Structure */
};

typedef struct PreprocessingStage PreprocessingStage, *PPreprocessingStage;

struct PreprocessingStage { /* PlaceHolder Structure */
};

typedef struct ExemplarStage ExemplarStage, *PExemplarStage;

struct ExemplarStage { /* PlaceHolder Structure */
};

typedef struct Pipeline Pipeline, *PPipeline;

struct Pipeline { /* PlaceHolder Structure */
};

typedef enum GPUTIMESTAMP_STAGE {
} GPUTIMESTAMP_STAGE;

typedef struct HandTracker HandTracker, *PHandTracker;

struct HandTracker { /* PlaceHolder Structure */
};

typedef struct SamplerStateData SamplerStateData, *PSamplerStateData;

struct SamplerStateData { /* PlaceHolder Structure */
};

typedef enum HEAD_DETECTION_VISUALIZATION_TYPE {
} HEAD_DETECTION_VISUALIZATION_TYPE;

typedef struct StopWatch StopWatch, *PStopWatch;

struct StopWatch { /* PlaceHolder Structure */
};

typedef struct RenderStateData RenderStateData, *PRenderStateData;

struct RenderStateData { /* PlaceHolder Structure */
};

typedef struct ModelFittingStage ModelFittingStage, *PModelFittingStage;

struct ModelFittingStage { /* PlaceHolder Structure */
};

typedef struct BlobState BlobState, *PBlobState;

struct BlobState { /* PlaceHolder Structure */
};

typedef struct PlayerState PlayerState, *PPlayerState;

struct PlayerState { /* PlaceHolder Structure */
};

typedef struct CentroidState CentroidState, *PCentroidState;

struct CentroidState { /* PlaceHolder Structure */
};

typedef struct RefCount RefCount, *PRefCount;

struct RefCount { /* PlaceHolder Structure */
};

typedef struct MovingWindow<Nui::Fitness::VelocitySample,10> MovingWindow<Nui::Fitness::VelocitySample,10>, *PMovingWindow<Nui::Fitness::VelocitySample,10>;

struct MovingWindow<Nui::Fitness::VelocitySample,10> { /* PlaceHolder Structure */
};

typedef struct JointVelocity JointVelocity, *PJointVelocity;

struct JointVelocity { /* PlaceHolder Structure */
};

typedef struct JointVelocities JointVelocities, *PJointVelocities;

struct JointVelocities { /* PlaceHolder Structure */
};

typedef struct NUIP_FITNESS_STATE NUIP_FITNESS_STATE, *PNUIP_FITNESS_STATE;

struct NUIP_FITNESS_STATE { /* PlaceHolder Structure */
};

typedef struct CalorieCounter CalorieCounter, *PCalorieCounter;

struct CalorieCounter { /* PlaceHolder Structure */
};

typedef enum NUIP_TRUECOLOR_SCENE_TYPE {
} NUIP_TRUECOLOR_SCENE_TYPE;

typedef enum RecipeAction {
} RecipeAction;

typedef struct FaceDetectionData FaceDetectionData, *PFaceDetectionData;

struct FaceDetectionData { /* PlaceHolder Structure */
};

typedef enum NUIP_TRUECOLOR_EXPOSURE_VALUE {
} NUIP_TRUECOLOR_EXPOSURE_VALUE;

typedef struct NUIP_TRUECOLOR_DEBUG_DATA NUIP_TRUECOLOR_DEBUG_DATA, *PNUIP_TRUECOLOR_DEBUG_DATA;

struct NUIP_TRUECOLOR_DEBUG_DATA { /* PlaceHolder Structure */
};

typedef struct ImageAnalysis ImageAnalysis, *PImageAnalysis;

struct ImageAnalysis { /* PlaceHolder Structure */
};

typedef struct ThreeTapMedianFilter ThreeTapMedianFilter, *PThreeTapMedianFilter;

struct ThreeTapMedianFilter { /* PlaceHolder Structure */
};

typedef struct ExposureRecipe ExposureRecipe, *PExposureRecipe;

struct ExposureRecipe { /* PlaceHolder Structure */
};

typedef struct TrueColorAutoExposure TrueColorAutoExposure, *PTrueColorAutoExposure;

struct TrueColorAutoExposure { /* PlaceHolder Structure */
};

typedef struct NUIP_TRUECOLOR_STATE NUIP_TRUECOLOR_STATE, *PNUIP_TRUECOLOR_STATE;

struct NUIP_TRUECOLOR_STATE { /* PlaceHolder Structure */
};

typedef struct FaceDetector FaceDetector, *PFaceDetector;

struct FaceDetector { /* PlaceHolder Structure */
};

typedef struct SceneEstimation SceneEstimation, *PSceneEstimation;

struct SceneEstimation { /* PlaceHolder Structure */
};

typedef struct IlluminationEstimation IlluminationEstimation, *PIlluminationEstimation;

struct IlluminationEstimation { /* PlaceHolder Structure */
};

typedef struct ExposureControlSystem ExposureControlSystem, *PExposureControlSystem;

struct ExposureControlSystem { /* PlaceHolder Structure */
};

typedef struct RecipeTable RecipeTable, *PRecipeTable;

struct RecipeTable { /* PlaceHolder Structure */
};

typedef struct ImagingPipelineInverter ImagingPipelineInverter, *PImagingPipelineInverter;

struct ImagingPipelineInverter { /* PlaceHolder Structure */
};

typedef struct ControlMethod ControlMethod, *PControlMethod;

struct ControlMethod { /* PlaceHolder Structure */
};

typedef struct RecipeEntry RecipeEntry, *PRecipeEntry;

struct RecipeEntry { /* PlaceHolder Structure */
};

typedef enum ControlResponseMode {
} ControlResponseMode;

typedef struct array_iter array_iter, *Parray_iter;

struct array_iter { /* PlaceHolder Structure */
};

typedef struct FaceInputData FaceInputData, *PFaceInputData;

struct FaceInputData { /* PlaceHolder Structure */
};

typedef struct FaceInputFrame FaceInputFrame, *PFaceInputFrame;

struct FaceInputFrame { /* PlaceHolder Structure */
};

typedef enum ANGLE_TYPE {
} ANGLE_TYPE;

typedef struct LDARegressor LDARegressor, *PLDARegressor;

struct LDARegressor { /* PlaceHolder Structure */
};

typedef struct VolatileData VolatileData, *PVolatileData;

struct VolatileData { /* PlaceHolder Structure */
};

typedef struct knn_finder<float> knn_finder<float>, *Pknn_finder<float>;

struct knn_finder<float> { /* PlaceHolder Structure */
};

typedef struct HeadOrientationRuntime HeadOrientationRuntime, *PHeadOrientationRuntime;

struct HeadOrientationRuntime { /* PlaceHolder Structure */
};

typedef struct AllocationRecord AllocationRecord, *PAllocationRecord;

struct AllocationRecord { /* PlaceHolder Structure */
};

typedef enum MemType {
} MemType;

typedef struct LuaFunction<void> LuaFunction<void>, *PLuaFunction<void>;

struct LuaFunction<void> { /* PlaceHolder Structure */
};

typedef struct LuaStateOutFile LuaStateOutFile, *PLuaStateOutFile;

struct LuaStateOutFile { /* PlaceHolder Structure */
};

typedef struct LuaObject LuaObject, *PLuaObject;

struct LuaObject { /* PlaceHolder Structure */
};

typedef struct GamepadCommand GamepadCommand, *PGamepadCommand;

struct GamepadCommand { /* PlaceHolder Structure */
};

typedef enum BD_HTTP_OPERATION {
} BD_HTTP_OPERATION;

typedef struct SFilterParameters SFilterParameters, *PSFilterParameters;

struct SFilterParameters { /* PlaceHolder Structure */
};

typedef enum EAudioFormat {
} EAudioFormat;

typedef struct bdControlChunkStore bdControlChunkStore, *PbdControlChunkStore;

struct bdControlChunkStore { /* PlaceHolder Structure */
};

typedef struct _XCAM_COMP_CONFIG_ENTRY _XCAM_COMP_CONFIG_ENTRY, *P_XCAM_COMP_CONFIG_ENTRY;

struct _XCAM_COMP_CONFIG_ENTRY { /* PlaceHolder Structure */
};

typedef struct _XCAM_OVERLAPPED_INFO _XCAM_OVERLAPPED_INFO, *P_XCAM_OVERLAPPED_INFO;

struct _XCAM_OVERLAPPED_INFO { /* PlaceHolder Structure */
};

typedef struct CXCamVideo CXCamVideo, *PCXCamVideo;

struct CXCamVideo { /* PlaceHolder Structure */
};

typedef struct CObjectRefCount CObjectRefCount, *PCObjectRefCount;

struct CObjectRefCount { /* PlaceHolder Structure */
};

typedef struct vt vt, *Pvt;

struct vt { /* PlaceHolder Class Structure */
};

typedef struct _LDBL12 _LDBL12, *P_LDBL12;

struct _LDBL12 {
    uchar ld12[12];
};

typedef struct _CRT_FLOAT _CRT_FLOAT, *P_CRT_FLOAT;

struct _CRT_FLOAT {
    float f;
};

typedef struct _CRT_DOUBLE _CRT_DOUBLE, *P_CRT_DOUBLE;

struct _CRT_DOUBLE {
    double x;
};

typedef int (*_onexit_t)(void);

typedef uint size_t;

typedef ushort wint_t;

typedef struct localeinfo_struct localeinfo_struct, *Plocaleinfo_struct;

struct localeinfo_struct {
    pthreadlocinfo locinfo;
    pthreadmbcinfo mbcinfo;
};

typedef int errno_t;

typedef int intptr_t;

typedef struct localeinfo_struct *_locale_t;

typedef longlong __time64_t;

typedef size_t rsize_t;

