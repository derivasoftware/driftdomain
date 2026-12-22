// Linked on Windows into dd and into a generated domain's command (DS-1370). There the C library writes "\r\n" for each
// "\n" of its standard streams; a document a command prints is the same bytes on every system.
#include <fcntl.h>
#include <io.h>
#include <stdio.h>

namespace {
const bool kBytes = _setmode(_fileno(stdout), _O_BINARY) != -1 && _setmode(_fileno(stderr), _O_BINARY) != -1;
}  // namespace
