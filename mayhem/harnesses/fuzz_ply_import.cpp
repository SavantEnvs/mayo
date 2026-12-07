// libFuzzer harness: Mayo's PLY reader (src/io_ply/io_ply_reader.cpp over the bundled 3rdparty/miniply).
// Input bytes -> temp "*.ply" file -> IO::System::importInDocument() with only PlyFactoryReader registered,
// i.e. the same public import path mayo / mayo-conv use for a file of this format.
#include "fuzz_common.h"
#include "io_ply/io_ply_reader.h"

#include <memory>

static Mayo::IO::System* ioSystem()
{
    static Mayo::IO::System* sys = [] {
        auto* s = new Mayo::IO::System;
        s->addFactoryReader(std::make_unique<Mayo::IO::PlyFactoryReader>());
        return s;
    }();
    return sys;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const std::string path = MayoFuzz::writeTempFile(data, size, ".ply");
    if (path.empty())
        return 0;
    MayoFuzz::importAndThen(*ioSystem(), path, [](const Mayo::DocumentPtr&) {});
    unlink(path.c_str());
    return 0;
}
