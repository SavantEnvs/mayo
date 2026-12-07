// libFuzzer harness: Mayo's own OFF reader (src/io_off/io_off_reader.cpp).
// Input bytes -> temp "*.off" file -> IO::System::importInDocument() with only OffFactoryReader registered,
// i.e. the same public import path mayo / mayo-conv use for a file of this format.
#include "fuzz_common.h"
#include "io_off/io_off_reader.h"

#include <memory>

static Mayo::IO::System* ioSystem()
{
    static Mayo::IO::System* sys = [] {
        auto* s = new Mayo::IO::System;
        s->addFactoryReader(std::make_unique<Mayo::IO::OffFactoryReader>());
        return s;
    }();
    return sys;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    const std::string path = MayoFuzz::writeTempFile(data, size, ".off");
    if (path.empty())
        return 0;
    MayoFuzz::importAndThen(*ioSystem(), path, [](const Mayo::DocumentPtr&) {});
    unlink(path.c_str());
    return 0;
}
