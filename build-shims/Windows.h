// Shim for the Linux/mingw cross-compile build only (see ../Makefile).
// mingw-w64 ships its system header as lowercase "windows.h"; source here
// includes it as "Windows.h" (works fine on Windows' case-insensitive
// filesystem, fails on a case-sensitive one). Redirect rather than patch
// the addon's own source.
#include <windows.h>
