// libFuzzer harness: Mayo's own DXF reader (src/io_dxf: dxf_parser.cpp + entity->BRep transfer in io_dxf.cpp).
// Input bytes -> temp "*.dxf" file -> IO::System::importInDocument() with only DxfFactoryReader registered,
// i.e. the same public import path mayo / mayo-conv use for a file of this format.
#include "fuzz_common.h"
#include "io_dxf/io_dxf.h"

#include <memory>

static Mayo::IO::System* ioSystem()
{
    static Mayo::IO::System* sys = [] {
        auto* s = new Mayo::IO::System;
        s->addFactoryReader(std::make_unique<Mayo::IO::DxfFactoryReader>());
        return s;
    }();
    return sys;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const std::string path = MayoFuzz::writeTempFile(data, size, ".dxf");
    if (path.empty())
        return 0;
    MayoFuzz::importAndThen(*ioSystem(), path, [](const Mayo::DocumentPtr&) {});
    unlink(path.c_str());
    return 0;
}
