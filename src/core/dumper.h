#pragma once
namespace qol::dumper {
// Writes cod2qol/dump/CoD2SP_s.unpacked.exe + imports.txt (once per process).
void dumpExe(const char* reason);
}
