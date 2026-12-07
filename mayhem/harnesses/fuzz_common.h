// Shared helpers for the Mayo import harnesses (Mayhem integration layer).
// Mayo's readers open their input by path (std::ifstream / OCCT readers), so each input is
// written to a fresh temp file (in $TMPDIR, falling back to /tmp) with the extension the
// reader expects, imported through the public IO::System::importInDocument() entry point,
// and the file is removed again. Each input gets a fresh Application + Document, so no state
// carries over between inputs; the IO::System (reader/writer registry) is read-only after init.
#pragma once

#include "base/application.h"
#include "base/document.h"
#include "base/io_system.h"
#include "base/application_item.h"

#include <Standard_Failure.hxx>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <string>
#include <unistd.h>

namespace MayoFuzz {

// Writes data to a new temp file "<tmpdir>/mayofuzzXXXXXX<suffix>"; returns "" on failure.
inline std::string writeTempFile(const uint8_t* data, size_t size, const char* suffix)
{
    const char* tmpdir = std::getenv("TMPDIR");
    std::string tmpl = std::string(tmpdir && *tmpdir ? tmpdir : "/tmp") + "/mayofuzzXXXXXX" + suffix;
    const int fd = mkstemps(tmpl.data(), static_cast<int>(std::char_traits<char>::length(suffix)));
    if (fd < 0)
        return {};
    size_t off = 0;
    while (off < size) {
        const ssize_t n = write(fd, data + off, size - off);
        if (n <= 0) {
            close(fd);
            unlink(tmpl.c_str());
            return {};
        }
        off += static_cast<size_t>(n);
    }
    close(fd);
    return tmpl;
}

// Imports `path` into a fresh document of a fresh Application, then calls fn(doc).
// OCCT signals malformed data with Standard_Failure exceptions, which Mayo's readers are
// expected to catch; anything escaping is caught here so only memory errors/UB/aborts count.
template<typename Fn>
inline void importAndThen(Mayo::IO::System& ioSystem, const std::string& path, Fn fn)
{
    using namespace Mayo;
    try {
        auto app = makeOccHandle<Application>();
        DocumentPtr doc = app->newDocument();
        if (ioSystem.importInDocument(doc, path))
            fn(doc);
        app->closeDocument(doc);
    } catch (const Standard_Failure&) {
    } catch (const std::exception&) {
    }
}

} // namespace MayoFuzz
