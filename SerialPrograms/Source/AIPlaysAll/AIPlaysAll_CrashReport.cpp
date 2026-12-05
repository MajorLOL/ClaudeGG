/*  AIPlaysAll Crash Report
 *
 *  Part of AIPlaysAll, which is based on Pokemon Automation
 *  (https://github.com/PokemonAutomation/).
 *
 */

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <stdexcept>
#include <string>
#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QLocale>
#include <QMessageBox>
#include <QMimeData>
#include <QProcess>
#include <QPushButton>
#include <QUrl>
#include "Common/Cpp/Exceptions.h"
#include "CommonFramework/Logging/Logger.h"
#include "AIPlaysAll_Language.h"
#include "AIPlaysAll_Scrub.h"
#include "AIPlaysAll_CrashReport.h"

#if defined(_WIN32)
#include <Windows.h>
#include <DbgHelp.h>
#include <psapi.h>
#include <csignal>
#if defined(_MSC_VER)
#pragma comment(lib, "Dbghelp.lib")
#endif
#endif

namespace PokemonAutomation{
namespace AIPlaysAll{


const char* const CRASH_TEST_OPTION = "--crash-test";
const char* const CRASH_CHILD_OPTION = "--crash-test-child";


namespace{

const char* const CRASH_TEXT_NAME = "Crash.txt";
const char* const CRASH_LOG_NAME = "Log.log";
const char* const CRASH_DUMP_NAME = "Minidump.dmp";
const char* const CRASH_MD_NAME = "Crash.md";
const char* const CRASH_OFFERED_NAME = "Offered";

//  Like the Copy for Claude of the programs page: up to this much as text
//  on the clipboard, more as a file.
constexpr int CHAT_TEXT_LIMIT = 20000;
//  How much of the log at the crash goes into the report.
constexpr int LOG_REPORT_CHARS = 40000;

}



//  ---- at the crash (Windows)

#if defined(_WIN32)
namespace{

//  All put ready by install_crash_reporting(): at the crash the heap may be
//  broken, and the stack may be full (a stack overflow), so the writing
//  happens in a thread of its own from these.
wchar_t g_debug_folder[1024];
wchar_t g_log_file[1024];
wchar_t g_exe_folder[1024];
char g_build[160];
bool g_installed = false;

volatile LONG g_writing = 0;
const char* g_kind = "";
char g_message[2048];
EXCEPTION_POINTERS* g_exception = nullptr;
EXCEPTION_RECORD g_own_record;
CONTEXT g_context;
EXCEPTION_POINTERS g_own_pointers;
HANDLE g_thread = nullptr;
DWORD g_thread_id = 0;

wchar_t g_folder[1200];
char g_text[64 * 1024];
size_t g_text_used = 0;
char g_log_buffer[512 * 1024];
alignas(SYMBOL_INFO) char g_symbol_buffer[sizeof(SYMBOL_INFO) + 512];

//  The code that marks the dump of a crash without an exception of
//  Windows (std::terminate, abort, ...): "E0" = made by a program, "AA".
constexpr DWORD OWN_CRASH_CODE = 0xE0AA0001;


void add(const char* format, ...){
    if (g_text_used + 1 >= sizeof(g_text)){
        return;
    }
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(g_text + g_text_used, sizeof(g_text) - g_text_used, format, args);
    va_end(args);
    if (written > 0){
        g_text_used += (size_t)written;
        if (g_text_used >= sizeof(g_text)){
            g_text_used = sizeof(g_text) - 1;
        }
    }
}

void to_wide(const std::string& text, wchar_t* out, size_t size){
    out[0] = 0;
    if (text.empty()){
        return;
    }
    const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), -1, out, (int)size);
    if (length <= 0){
        out[0] = 0;
    }
    out[size - 1] = 0;
}

const char* exception_name(DWORD code){
    switch (code){
    case EXCEPTION_ACCESS_VIOLATION:         return "EXCEPTION_ACCESS_VIOLATION";
    case EXCEPTION_ARRAY_BOUNDS_EXCEEDED:    return "EXCEPTION_ARRAY_BOUNDS_EXCEEDED";
    case EXCEPTION_DATATYPE_MISALIGNMENT:    return "EXCEPTION_DATATYPE_MISALIGNMENT";
    case EXCEPTION_FLT_DIVIDE_BY_ZERO:       return "EXCEPTION_FLT_DIVIDE_BY_ZERO";
    case EXCEPTION_FLT_INVALID_OPERATION:    return "EXCEPTION_FLT_INVALID_OPERATION";
    case EXCEPTION_ILLEGAL_INSTRUCTION:      return "EXCEPTION_ILLEGAL_INSTRUCTION";
    case EXCEPTION_IN_PAGE_ERROR:            return "EXCEPTION_IN_PAGE_ERROR";
    case EXCEPTION_INT_DIVIDE_BY_ZERO:       return "EXCEPTION_INT_DIVIDE_BY_ZERO";
    case EXCEPTION_PRIV_INSTRUCTION:         return "EXCEPTION_PRIV_INSTRUCTION";
    case EXCEPTION_STACK_OVERFLOW:           return "EXCEPTION_STACK_OVERFLOW";
    case EXCEPTION_NONCONTINUABLE_EXCEPTION: return "EXCEPTION_NONCONTINUABLE_EXCEPTION";
    case EXCEPTION_INVALID_HANDLE:           return "EXCEPTION_INVALID_HANDLE";
    case 0xC0000409:                         return "STATUS_STACK_BUFFER_OVERRUN (fail fast)";
    case 0xC0000374:                         return "STATUS_HEAP_CORRUPTION";
    case 0xC0000017:                         return "STATUS_NO_MEMORY";
    case 0xE06D7363:                         return "C++ exception that nobody caught";
    case OWN_CRASH_CODE:                     return "(no exception of Windows)";
    default:                                 return "";
    }
}

//  "AIPlaysAll.exe+0x12ab34": the module of an address and where in it.
void add_module_of(DWORD64 address){
    HMODULE module = nullptr;
    if (!GetModuleHandleExW(
        GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
        (LPCWSTR)(uintptr_t)address, &module
    ) || module == nullptr){
        add("0x%llx", (unsigned long long)address);
        return;
    }
    wchar_t path[1024];
    const DWORD length = GetModuleFileNameW(module, path, 1024);
    path[length < 1024 ? length : 1023] = 0;
    const wchar_t* name = path;
    for (const wchar_t* c = path; *c; c++){
        if (*c == L'\\' || *c == L'/'){
            name = c + 1;
        }
    }
    char utf8[512];
    if (WideCharToMultiByte(CP_UTF8, 0, name, -1, utf8, sizeof(utf8), nullptr, nullptr) <= 0){
        std::strcpy(utf8, "?");
    }
    add("%s+0x%llx", utf8, (unsigned long long)(address - (DWORD64)(uintptr_t)module));
}

void add_frame(int index, DWORD64 address, bool symbols){
    add("  #%d ", index);
    add_module_of(address);
    if (symbols){
        SYMBOL_INFO* symbol = reinterpret_cast<SYMBOL_INFO*>(g_symbol_buffer);
        std::memset(g_symbol_buffer, 0, sizeof(g_symbol_buffer));
        symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
        symbol->MaxNameLen = 511;
        DWORD64 displacement = 0;
        if (SymFromAddr(GetCurrentProcess(), address, &displacement, symbol)){
            add(" %s+0x%llx", symbol->Name, (unsigned long long)displacement);
        }
    }
    add("\n");
}

//  The stack of the thread that crashed, from its context. With the PDB
//  next to the program (a developer's build) also the names of the
//  functions; else the modules and offsets, which a developer can look up
//  with the PDB of the build.
void add_stack(){
    add("\nStack:\n");
    HANDLE process = GetCurrentProcess();
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS | SYMOPT_FAIL_CRITICAL_ERRORS | SYMOPT_NO_PROMPTS);
    //  Only the folder of the program: never a symbol server on the network.
    const bool symbols = SymInitializeW(process, g_exe_folder[0] ? g_exe_folder : nullptr, TRUE) != FALSE;
#if defined(_M_X64) || defined(__x86_64__)
    CONTEXT context = g_context;
    STACKFRAME64 frame;
    std::memset(&frame, 0, sizeof(frame));
    frame.AddrPC.Offset = context.Rip;
    frame.AddrPC.Mode = AddrModeFlat;
    frame.AddrFrame.Offset = context.Rbp;
    frame.AddrFrame.Mode = AddrModeFlat;
    frame.AddrStack.Offset = context.Rsp;
    frame.AddrStack.Mode = AddrModeFlat;
    int index = 0;
    while (index < 64){
        if (!StackWalk64(
            IMAGE_FILE_MACHINE_AMD64, process, g_thread ? g_thread : GetCurrentThread(),
            &frame, &context, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr
        )){
            break;
        }
        if (frame.AddrPC.Offset == 0){
            break;
        }
        add_frame(index++, frame.AddrPC.Offset, symbols);
    }
    if (index == 0){
        add("  (the stack could not be read)\n");
    }
#else
    void* frames[64];
    const USHORT count = CaptureStackBackTrace(0, 64, frames, nullptr);
    for (USHORT c = 0; c < count; c++){
        add_frame(c, (DWORD64)(uintptr_t)frames[c], symbols);
    }
#endif
    if (symbols){
        SymCleanup(process);
    }
}


#if defined(_MSC_VER) && defined(_M_X64)
//  The layout that MSVC gives a thrown C++ exception on x64 (the parameters
//  of exception 0xE06D7363): offsets from the base of the module.
struct ThrowInfoX64{
    unsigned attributes;
    int unwind;
    int forward_compat;
    int catchable_types;
};
struct CatchableTypeArrayX64{
    int count;
    int types[1];
};
struct DisplacementX64{
    int mdisp;
    int pdisp;
    int vdisp;
};
struct CatchableTypeX64{
    unsigned properties;
    int type;
    DisplacementX64 displacement;
    int size;
    int copy;
};
struct TypeDescriptorX64{
    const void* vftable;
    void* spare;
    char name[1];
};

//  ".?AVruntime_error@std@@" -> "std::runtime_error".
void readable_type(const char* decorated, char* out, size_t size){
    out[0] = 0;
    if (std::strncmp(decorated, ".?A", 3) != 0 || decorated[3] == 0){
        std::snprintf(out, size, "%s", decorated);
        return;
    }
    const char* parts[8];
    size_t lengths[8];
    int count = 0;
    const char* start = decorated + 4;
    while (*start && *start != '@' && count < 8){
        const char* end = std::strchr(start, '@');
        if (end == nullptr){
            end = start + std::strlen(start);
        }
        parts[count] = start;
        lengths[count] = (size_t)(end - start);
        count++;
        start = *end ? end + 1 : end;
    }
    size_t used = 0;
    for (int c = count; c-- > 0;){
        const int written = std::snprintf(out + used, size - used, "%.*s%s", (int)lengths[c], parts[c], c > 0 ? "::" : "");
        if (written <= 0 || used + (size_t)written >= size){
            break;
        }
        used += (size_t)written;
    }
}

//  Without __try: a function with a std::string cannot have one.
void pa_exception_message(const PokemonAutomation::Exception* exception, char* out, size_t size){
    const std::string message = exception->message();
    std::snprintf(out, size, "%s: %s", exception->name(), message.c_str());
}

//  The type of a C++ exception that nobody caught and its message (what(),
//  or message() of Pokemon Automation's exceptions), read from the
//  exception itself. Whatever goes wrong here leaves "out" as it is.
void cpp_exception_text(const EXCEPTION_RECORD* record, char* out, size_t size){
    __try{
        if (record->NumberParameters < 4){
            return;
        }
        const char* object = reinterpret_cast<const char*>(record->ExceptionInformation[1]);
        const ThrowInfoX64* info = reinterpret_cast<const ThrowInfoX64*>(record->ExceptionInformation[2]);
        const char* base = reinterpret_cast<const char*>(record->ExceptionInformation[3]);
        if (object == nullptr || info == nullptr || base == nullptr || info->catchable_types == 0){
            return;
        }
        const CatchableTypeArrayX64* types = reinterpret_cast<const CatchableTypeArrayX64*>(base + info->catchable_types);
        char type_name[256] = "";
        char message[1536] = "";
        for (int c = 0; c < types->count && c < 32; c++){
            const CatchableTypeX64* type = reinterpret_cast<const CatchableTypeX64*>(base + types->types[c]);
            const TypeDescriptorX64* descriptor = reinterpret_cast<const TypeDescriptorX64*>(base + type->type);
            if (c == 0){
                readable_type(descriptor->name, type_name, sizeof(type_name));
            }
            if (type->displacement.pdisp >= 0 || message[0] != 0){
                continue;
            }
            const char* subobject = object + type->displacement.mdisp;
            if (std::strcmp(descriptor->name, ".?AVException@PokemonAutomation@@") == 0){
                pa_exception_message(reinterpret_cast<const PokemonAutomation::Exception*>(subobject), message, sizeof(message));
            }else if (std::strcmp(descriptor->name, ".?AVexception@std@@") == 0){
                std::snprintf(message, sizeof(message), "%s", reinterpret_cast<const std::exception*>(subobject)->what());
            }
        }
        if (message[0]){
            std::snprintf(out, size, "%s: %s", type_name, message);
        }else if (type_name[0]){
            std::snprintf(out, size, "%s", type_name);
        }
    }__except (EXCEPTION_EXECUTE_HANDLER){
    }
}
#else
void cpp_exception_text(const EXCEPTION_RECORD*, char*, size_t){}
#endif


bool write_file(const wchar_t* name, const void* data, size_t size){
    wchar_t path[1300];
    _snwprintf(path, 1300, L"%ls\\%ls", g_folder, name);
    path[1299] = 0;
    HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE){
        return false;
    }
    DWORD written = 0;
    const BOOL ok = WriteFile(file, data, (DWORD)size, &written, nullptr);
    CloseHandle(file);
    return ok && written == size;
}

//  The end of the log file, from the start of a line.
void copy_log_tail(){
    if (g_log_file[0] == 0){
        return;
    }
    HANDLE file = CreateFileW(
        g_log_file, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr
    );
    if (file == INVALID_HANDLE_VALUE){
        return;
    }
    LARGE_INTEGER size;
    if (!GetFileSizeEx(file, &size)){
        CloseHandle(file);
        return;
    }
    LARGE_INTEGER start;
    start.QuadPart = size.QuadPart > (LONGLONG)sizeof(g_log_buffer) ? size.QuadPart - (LONGLONG)sizeof(g_log_buffer) : 0;
    DWORD bytes_read = 0;
    const bool ok = SetFilePointerEx(file, start, nullptr, FILE_BEGIN) &&
        ReadFile(file, g_log_buffer, (DWORD)sizeof(g_log_buffer), &bytes_read, nullptr);
    CloseHandle(file);
    if (!ok || bytes_read == 0){
        return;
    }
    size_t first = 0;
    if (start.QuadPart > 0){
        while (first < bytes_read && g_log_buffer[first] != '\n'){
            first++;
        }
        if (first < bytes_read){
            first++;
        }
    }
    write_file(L"Log.log", g_log_buffer + first, bytes_read - first);
}

void write_dump(){
    wchar_t path[1300];
    _snwprintf(path, 1300, L"%ls\\Minidump.dmp", g_folder);
    path[1299] = 0;
    HANDLE file = CreateFileW(path, GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE){
        return;
    }
    MINIDUMP_EXCEPTION_INFORMATION info;
    info.ThreadId = g_thread_id;
    info.ExceptionPointers = g_exception ? g_exception : &g_own_pointers;
    info.ClientPointers = FALSE;
    MiniDumpWriteDump(
        GetCurrentProcess(), GetCurrentProcessId(), file,
        (MINIDUMP_TYPE)(MiniDumpNormal | MiniDumpWithThreadInfo | MiniDumpWithUnloadedModules),
        &info, nullptr, nullptr
    );
    CloseHandle(file);
}

void write_crash_now(){
    SYSTEMTIME now;
    GetLocalTime(&now);
    CreateDirectoryW(g_debug_folder, nullptr);
    _snwprintf(
        g_folder, 1200, L"%ls\\Crash-%04u%02u%02u-%02u%02u%02u", g_debug_folder,
        now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond
    );
    g_folder[1199] = 0;
    CreateDirectoryW(g_folder, nullptr);

    g_text_used = 0;
    g_text[0] = 0;
    add("Build: %s\n", g_build);
    add("Time: %04u-%02u-%02u %02u:%02u:%02u\n", now.wYear, now.wMonth, now.wDay, now.wHour, now.wMinute, now.wSecond);
    add("Kind: %s\n", g_kind);
    const EXCEPTION_RECORD* record = g_exception ? g_exception->ExceptionRecord : nullptr;
    if (record){
        add("Exception: 0x%08lX %s\n", (unsigned long)record->ExceptionCode, exception_name(record->ExceptionCode));
        add("Where: ");
        add_module_of((DWORD64)(uintptr_t)record->ExceptionAddress);
        add("\n");
        if ((record->ExceptionCode == EXCEPTION_ACCESS_VIOLATION || record->ExceptionCode == EXCEPTION_IN_PAGE_ERROR) &&
            record->NumberParameters >= 2
        ){
            const ULONG_PTR how = record->ExceptionInformation[0];
            add("Access: %s at 0x%llx\n",
                how == 0 ? "read" : how == 1 ? "write" : how == 8 ? "execute" : "access",
                (unsigned long long)record->ExceptionInformation[1]
            );
        }
        if (record->ExceptionCode == 0xE06D7363 && g_message[0] == 0){
            cpp_exception_text(record, g_message, sizeof(g_message));
        }
    }
    if (g_message[0]){
        add("Message: %s\n", g_message);
    }
    add("Thread: %lu\n", (unsigned long)g_thread_id);
    {
        FILETIME created, exited, kernel, user, current;
        if (GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user)){
            GetSystemTimeAsFileTime(&current);
            ULARGE_INTEGER a, b;
            a.LowPart = created.dwLowDateTime;
            a.HighPart = created.dwHighDateTime;
            b.LowPart = current.dwLowDateTime;
            b.HighPart = current.dwHighDateTime;
            const unsigned long long seconds = b.QuadPart > a.QuadPart ? (b.QuadPart - a.QuadPart) / 10000000ull : 0;
            add("Running for: %llu h %02llu min %02llu s\n", seconds / 3600, seconds / 60 % 60, seconds % 60);
        }
    }
    {
        PROCESS_MEMORY_COUNTERS_EX memory;
        std::memset(&memory, 0, sizeof(memory));
        memory.cb = sizeof(memory);
        MEMORYSTATUSEX pc;
        std::memset(&pc, 0, sizeof(pc));
        pc.dwLength = sizeof(pc);
        if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&memory), sizeof(memory)) &&
            GlobalMemoryStatusEx(&pc)
        ){
            add("Memory: program %llu MB (committed %llu MB), PC %lu%% in use of %llu MB\n",
                (unsigned long long)(memory.WorkingSetSize >> 20),
                (unsigned long long)(memory.PrivateUsage >> 20),
                (unsigned long)pc.dwMemoryLoad,
                (unsigned long long)(pc.ullTotalPhys >> 20)
            );
        }
    }
    //  What is known so far, before the stack and the dump (that take long
    //  and could fail themselves).
    write_file(L"Crash.txt", g_text, g_text_used);
    copy_log_tail();
    add_stack();
    write_file(L"Crash.txt", g_text, g_text_used);
    write_dump();
}

DWORD WINAPI write_crash_thread(void*){
    write_crash_now();
    return 0;
}

//  Once per process: the first crash is the one that counts (a crash in
//  the handler of another does not write over it).
void write_crash(const char* kind, EXCEPTION_POINTERS* pointers, const char* message){
    if (!g_installed || InterlockedExchange(&g_writing, 1) != 0){
        return;
    }
    g_kind = kind;
    g_exception = pointers;
    g_message[0] = 0;
    if (message){
        std::snprintf(g_message, sizeof(g_message), "%s", message);
    }
    if (pointers && pointers->ContextRecord){
        g_context = *pointers->ContextRecord;
    }else{
        RtlCaptureContext(&g_context);
        std::memset(&g_own_record, 0, sizeof(g_own_record));
        g_own_record.ExceptionCode = OWN_CRASH_CODE;
        g_own_record.ExceptionAddress = (void*)(uintptr_t)
#if defined(_M_X64) || defined(__x86_64__)
            g_context.Rip;
#else
            0;
#endif
        g_own_pointers.ExceptionRecord = &g_own_record;
        g_own_pointers.ContextRecord = &g_context;
    }
    g_thread_id = GetCurrentThreadId();
    g_thread = nullptr;
    DuplicateHandle(GetCurrentProcess(), GetCurrentThread(), GetCurrentProcess(), &g_thread, 0, FALSE, DUPLICATE_SAME_ACCESS);
    HANDLE writer = CreateThread(nullptr, 1 << 20, write_crash_thread, nullptr, 0, nullptr);
    if (writer){
        WaitForSingleObject(writer, 90000);
        CloseHandle(writer);
    }else{
        write_crash_now();
    }
}

LONG WINAPI on_unhandled_exception(EXCEPTION_POINTERS* pointers){
    write_crash("Unhandled exception", pointers, nullptr);
    //  Windows goes on as it would without this: the program closes (and
    //  Windows Error Reporting gets it).
    return EXCEPTION_CONTINUE_SEARCH;
}

void on_terminate(){
    char message[1800] = "std::terminate was called without an exception.";
    try{
        if (std::exception_ptr pending = std::current_exception()){
            std::rethrow_exception(pending);
        }
    }catch (const PokemonAutomation::Exception& error){
        std::snprintf(message, sizeof(message), "C++ exception that nobody caught: %s: %s", error.name(), error.message().c_str());
    }catch (const std::exception& error){
        std::snprintf(message, sizeof(message), "C++ exception that nobody caught: %s", error.what());
    }catch (...){
        std::snprintf(message, sizeof(message), "C++ exception that nobody caught (not a std::exception).");
    }
    write_crash("std::terminate", nullptr, message);
    std::abort();
}

void on_abort(int){
    write_crash(
        "abort()", nullptr,
        "abort() was called: qFatal, a failed check, or std::terminate in a thread other than the main one."
    );
}

void __cdecl on_purecall(){
    write_crash("Pure virtual call", nullptr, "A pure virtual function was called (an object used after it was destroyed?).");
    std::abort();
}

void __cdecl on_invalid_parameter(const wchar_t*, const wchar_t*, const wchar_t*, unsigned int, uintptr_t){
    write_crash("Invalid parameter", nullptr, "A function of the C runtime got an invalid parameter.");
    std::abort();
}

}
#endif



void install_crash_reporting(
    const std::string& debug_folder,
    const std::string& log_file,
    const std::string& build
){
#if defined(_WIN32)
    std::string folder = debug_folder;
    for (char& c : folder){
        if (c == '/'){
            c = '\\';
        }
    }
    while (folder.size() > 3 && folder.back() == '\\'){
        folder.pop_back();
    }
    to_wide(folder, g_debug_folder, sizeof(g_debug_folder) / sizeof(wchar_t));
    to_wide(log_file, g_log_file, sizeof(g_log_file) / sizeof(wchar_t));
    std::snprintf(g_build, sizeof(g_build), "%s", build.c_str());
    {
        const DWORD length = GetModuleFileNameW(nullptr, g_exe_folder, 1024);
        g_exe_folder[length < 1024 ? length : 1023] = 0;
        wchar_t* last = nullptr;
        for (wchar_t* c = g_exe_folder; *c; c++){
            if (*c == L'\\' || *c == L'/'){
                last = c;
            }
        }
        if (last){
            *last = 0;
        }
    }
    if (!g_installed){
        g_installed = true;
        SetUnhandledExceptionFilter(on_unhandled_exception);
        std::set_terminate(on_terminate);
        std::signal(SIGABRT, on_abort);
        _set_purecall_handler(on_purecall);
        _set_invalid_parameter_handler(on_invalid_parameter);
    }
#else
    (void)debug_folder;
    (void)log_file;
    (void)build;
#endif
}



//  ---- at the next start

QStringList pending_crashes(const QString& debug_folder){
    QStringList out;
    const QDir folder(debug_folder);
    for (const QString& name : folder.entryList({"Crash-*"}, QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::Reversed)){
        const QDir crash(folder.filePath(name));
        if (crash.exists(CRASH_TEXT_NAME) && !crash.exists(CRASH_OFFERED_NAME)){
            out << crash.absolutePath();
        }
    }
    return out;
}

namespace{

QString read_text(const QString& path){
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)){
        return QString();
    }
    return QString::fromUtf8(file.readAll());
}

//  "Crash-20261204-183012" -> the time in the words of the language.
QString crash_time(const QString& crash_folder){
    const QString name = QFileInfo(crash_folder).fileName();
    const QDateTime when = QDateTime::fromString(name.mid(6), "yyyyMMdd-HHmmss");
    return when.isValid() ? QLocale().toString(when, QLocale::ShortFormat) : name;
}

}

QString crash_report(const QString& crash_folder){
    const QDir folder(crash_folder);
    QStringList out;
    out << "# AIPlaysAll crash report";
    out << "";
    out << "The program closed unexpectedly. Below: what Windows and the C++ runtime said, the stack of the thread"
           " that crashed, and the end of the log. The folder " + QFileInfo(crash_folder).fileName() +
           " also has " + CRASH_DUMP_NAME + " (" +
           (folder.exists(CRASH_DUMP_NAME) ? QString::number((QFileInfo(folder.filePath(CRASH_DUMP_NAME)).size() + 1023) / 1024) + " KB" : QString("missing")) +
           ") for a developer, to open with the PDB of the build.";
    out << "";
    out << "## What happened";
    out << "```";
    out << read_text(folder.filePath(CRASH_TEXT_NAME)).trimmed();
    out << "```";
    out << "";
    const QString log_text = read_text(folder.filePath(CRASH_LOG_NAME));
    out << "## The end of the log before the crash";
    if (log_text.trimmed().isEmpty()){
        out << "(no log)";
    }else{
        //  The last lines, as many as fit.
        const QStringList lines = log_text.split('\n');
        QStringList kept;
        int used = 0;
        for (qsizetype c = lines.size(); c-- > 0;){
            QString line = lines[c];
            if (line.endsWith('\r')){
                line.chop(1);
            }
            if (kept.isEmpty() && line.isEmpty()){
                continue;
            }
            if (used + line.size() + 1 > LOG_REPORT_CHARS){
                break;
            }
            used += (int)line.size() + 1;
            kept.prepend(line);
        }
        out << "```";
        out << kept;
        out << "```";
    }
    return scrub_private_text(out.join("\n")) + "\n";
}

void mark_crash_offered(const QString& crash_folder){
    QFile file(QDir(crash_folder).filePath(CRASH_OFFERED_NAME));
    if (file.open(QIODevice::WriteOnly)){
        file.write(QDateTime::currentDateTime().toString(Qt::ISODate).toUtf8());
    }
}

void offer_last_crash(QWidget* window, const QString& debug_folder){
    const QStringList crashes = pending_crashes(debug_folder);
    if (crashes.isEmpty()){
        return;
    }
    const QString newest = crashes.front();
    const QString name = QFileInfo(newest).fileName();
    const QString text = crash_report(newest);
    //  The report also as a file in the folder: to attach, and for the zip
    //  of a test log.
    const QString md_path = QDir(newest).filePath(CRASH_MD_NAME);
    {
        QFile file(md_path);
        if (file.open(QIODevice::WriteOnly)){
            file.write(text.toUtf8());
        }
    }
    //  Marked before the question: if the program crashes again while it is
    //  open, the next start does not ask about this one again.
    for (const QString& crash : crashes){
        mark_crash_offered(crash);
    }
    global_logger_tagged().log(
        "Crash: the last run closed unexpectedly (" + name.toStdString() + "): the report is in the folder Debug/" +
        name.toStdString() + (crashes.size() > 1 ? " (and " + std::to_string(crashes.size() - 1) + " older ones)" : std::string()) + ".",
        COLOR_RED
    );

    QMessageBox box(
        QMessageBox::Warning,
        tr_ui("The last run crashed"),
        tr_ui("AIPlaysAll closed unexpectedly the last time (%1). What went wrong is saved in the folder Debug/%2.").arg(crash_time(newest), name) +
            "\n\n" + tr_ui("Copy it for Claude and paste it into the chat to find out why, or open the folder to send it."),
        QMessageBox::NoButton,
        window
    );
    QPushButton* copy_button = box.addButton(tr_ui("Copy for Claude"), QMessageBox::AcceptRole);
    QPushButton* open_button = box.addButton(tr_ui("Open the folder"), QMessageBox::ActionRole);
    box.addButton(tr_ui("Not now"), QMessageBox::RejectRole);
    box.setDefaultButton(copy_button);
    box.exec();
    if (box.clickedButton() == copy_button){
        if (text.size() <= CHAT_TEXT_LIMIT || !QFile::exists(md_path)){
            QGuiApplication::clipboard()->setText(text);
        }else{
            //  As the Copy for Claude of the programs page: too long for a
            //  chat message, so the file, which Ctrl+V in the chat attaches.
            QMimeData* data = new QMimeData();
            data->setUrls({QUrl::fromLocalFile(md_path)});
            QGuiApplication::clipboard()->setMimeData(data);
            QDesktopServices::openUrl(QUrl::fromLocalFile(newest));
        }
    }else if (box.clickedButton() == open_button){
        QDesktopServices::openUrl(QUrl::fromLocalFile(newest));
    }
}



//  ---- the test

bool is_crash_child(int argc, char* argv[]){
    return argc >= 4 && std::strcmp(argv[1], CRASH_CHILD_OPTION) == 0;
}

namespace{
[[maybe_unused]] const char* const CRASH_TEST_LOG_LINE = "AIPlaysAll crash test: the last line before the crash.";
[[maybe_unused]] const char* const CRASH_TEST_MESSAGE = "crash test: a C++ exception that nobody caught";
}

int run_crash_child(int argc, char* argv[]){
    const std::string kind = argv[2];
    const std::string folder = argv[3];
#if defined(_WIN32)
    //  No window of Windows about the crash: nobody is there to close it.
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
    _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
    const std::string log_file = folder + "/child.log";
    {
        FILE* child_log = std::fopen(log_file.c_str(), "wb");
        if (child_log){
            std::fprintf(child_log, "The crash test starts.\r\n%s\r\n", CRASH_TEST_LOG_LINE);
            std::fclose(child_log);
        }
    }
    install_crash_reporting(folder, log_file, "crash test");
    if (kind == "access"){
        volatile int* nowhere = reinterpret_cast<volatile int*>(static_cast<uintptr_t>(argc) - static_cast<uintptr_t>(argc));
        *nowhere = 1;
    }else if (kind == "exception"){
        throw std::runtime_error(CRASH_TEST_MESSAGE);
    }else if (kind == "abort"){
        std::abort();
    }
    return 1;
#else
    (void)argc;
    (void)kind;
    (void)folder;
    return 2;
#endif
}

bool is_crash_test(int argc, char* argv[]){
    for (int i = 1; i < argc; i++){
        if (std::strcmp(argv[i], CRASH_TEST_OPTION) == 0){
            return true;
        }
    }
    return false;
}

int run_crash_test(int argc, char* argv[]){
    QString root;
    for (int i = 1; i + 1 < argc; i++){
        if (std::strcmp(argv[i], CRASH_TEST_OPTION) == 0){
            root = QString::fromLocal8Bit(argv[i + 1]);
        }
    }
    if (root.isEmpty()){
        root = QDir::temp().filePath("AIPlaysAll-crash-test");
    }
    QDir().mkpath(root);
    QStringList report;
    int failed = 0;
    auto check = [&](bool ok, const QString& what){
        report << QString(ok ? "PASS " : "FAIL ") + what;
        if (!ok){
            failed++;
        }
    };
#if !defined(_WIN32)
    (void)check;
    report << "SKIP the crash handlers are only on Windows.";
#else
    struct Case{
        const char* kind;
        const char* expected;
    };
    const Case cases[] = {
        {"access", "EXCEPTION_ACCESS_VIOLATION"},
        {"exception", CRASH_TEST_MESSAGE},
        {"abort", "abort()"},
    };
    for (const Case& item : cases){
        const QString kind = item.kind;
        const QString folder = QDir(root).filePath(kind);
        QDir(folder).removeRecursively();
        QDir().mkpath(folder);
        QProcess child;
        child.setProcessChannelMode(QProcess::MergedChannels);
        child.start(QCoreApplication::applicationFilePath(), {CRASH_CHILD_OPTION, kind, QDir::toNativeSeparators(folder)});
        const bool started = child.waitForStarted(30000);
        const bool finished = started && child.waitForFinished(180000);
        if (!finished){
            child.kill();
            child.waitForFinished(10000);
        }
        check(finished, kind + ": the program that crashes on purpose ended");
        check(finished && (child.exitStatus() == QProcess::CrashExit || child.exitCode() != 0),
            kind + ": it ended with an error (exit code " + QString::number(child.exitCode()) + ")");
        const QStringList crashes = pending_crashes(folder);
        check(crashes.size() == 1, kind + ": one folder Crash-<time> (" + QString::number(crashes.size()) + ")");
        if (crashes.size() != 1){
            continue;
        }
        const QDir crash(crashes.front());
        const QString crash_text = read_text(crash.filePath(CRASH_TEXT_NAME));
        check(crash_text.contains(item.expected), kind + ": Crash.txt says \"" + item.expected + "\"");
        check(crash_text.contains("Build: crash test"), kind + ": Crash.txt has the build");
        check(crash_text.contains("Stack:\n  #0 "), kind + ": Crash.txt has the stack");
        check(QFileInfo(crash.filePath(CRASH_DUMP_NAME)).size() > 0, kind + ": Minidump.dmp is there");
        check(read_text(crash.filePath(CRASH_LOG_NAME)).contains(CRASH_TEST_LOG_LINE), kind + ": Log.log has the end of the log");
        const QString text = crash_report(crash.absolutePath());
        check(text.startsWith("# AIPlaysAll crash report") && text.contains(item.expected) && text.contains(CRASH_TEST_LOG_LINE),
            kind + ": Copy for Claude has what happened and the log");
        mark_crash_offered(crash.absolutePath());
        check(pending_crashes(folder).isEmpty(), kind + ": once offered, not again");
        if (failed > 0){
            report << "---- Crash.txt of " + kind;
            report << crash_text;
        }
    }
#endif
    report << (failed == 0 ? "The crash test passed." : QString::number(failed) + " checks of the crash test FAILED.");
    QFile file(QDir(root).filePath("crash-test.txt"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)){
        file.write(report.join("\n").toUtf8());
        file.write("\n");
    }
    return failed == 0 ? 0 : 1;
}


}
}
