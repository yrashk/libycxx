// libycxx hosted: minimal C stdio declarations for raw WASI preview 1 without an external C
// library (_YCXX_WASI_RAW; definitions in src/pal/wasi/raw/pal_stdio.c).
#pragma once

#include <ycxx/config.hpp>
#include <ycxx/core/cstdarg.hpp>
#include <ycxx/core/cstddef.hpp>

extern "C" {
struct __ycxx_wasi_file;
using FILE = __ycxx_wasi_file;

extern FILE* stdin;
extern FILE* stdout;
extern FILE* stderr;

int fflush(FILE* stream) noexcept;
int fputc(int __ch, FILE* stream) noexcept;
int fputs(const char* s, FILE* stream) noexcept;
std::size_t fwrite(const void* ptr, std::size_t size, std::size_t __nmemb, FILE* stream) noexcept;
int putchar(int __ch) noexcept;
int puts(const char* s) noexcept;
int vfprintf(FILE* stream, const char* __fmt, std::va_list __ap) noexcept;
int fprintf(FILE* stream, const char* __fmt, ...) noexcept;
int vprintf(const char* __fmt, std::va_list __ap) noexcept;
int printf(const char* __fmt, ...) noexcept;
int vsnprintf(char* __buf, std::size_t n, const char* __fmt, std::va_list __ap) noexcept;
int snprintf(char* __buf, std::size_t n, const char* __fmt, ...) noexcept;
int vsprintf(char* __buf, const char* __fmt, std::va_list __ap) noexcept;
int sprintf(char* __buf, const char* __fmt, ...) noexcept;
}
