/*
Build wrapper for the bundled SQLite amalgamation used by the mod storage layer.
*/
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
#include "sqlite3.c"
