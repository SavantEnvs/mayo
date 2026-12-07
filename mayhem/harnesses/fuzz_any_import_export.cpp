// libFuzzer harness: content-probed import of any supported format, then export.
// Input bytes -> temp file WITHOUT an extension, so IO::System must identify the format with the
// predefined content probes (probeFormat_STEP/IGES/OCCBREP/STL/OBJ/PLY/OFF/...); the matching
// reader (DXF, OCC STEP/IGES/BREP/STL/OBJ/glTF/VRML wrappers, OFF, PLY) imports it into a document,
// exactly like mayo-conv does (src/cli/main.cpp). On success the imported document is exported
// through the OFF, PLY, OBJ and STL writers (io_off_writer, io_ply_writer, io_occ_* writers, mesh
// access), as tests/test_io.cpp does. Outputs go to temp files that are removed afterwards.
#include "fuzz_common.h"
#include "io_dxf/io_dxf.h"
#include "io_occ/io_occ.h"
#include "io_off/io_off_reader.h"
#include "io_off/io_off_writer.h"
#include "io_ply/io_ply_reader.h"
#include "io_ply/io_ply_writer.h"

#include <memory>

static Mayo::IO::System* ioSystem()
{
    using namespace Mayo;
    static IO::System* sys = [] {
        auto* s = new IO::System;
        s->addFactoryReader(std::make_unique<IO::DxfFactoryReader>());
        s->addFactoryReader(std::make_unique<IO::OccFactoryReader>());
        s->addFactoryReader(std::make_unique<IO::OffFactoryReader>());
        s->addFactoryReader(std::make_unique<IO::PlyFactoryReader>());
        s->addFactoryWriter(std::make_unique<IO::OccFactoryWriter>());
        s->addFactoryWriter(std::make_unique<IO::OffFactoryWriter>());
        s->addFactoryWriter(std::make_unique<IO::PlyFactoryWriter>());
        IO::addPredefinedFormatProbes(s);
        return s;
    }();
    return sys;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    using namespace Mayo;
    const std::string path = MayoFuzz::writeTempFile(data, size, "");
    if (path.empty())
        return 0;
    IO::System* sys = ioSystem();
    MayoFuzz::importAndThen(*sys, path, [sys](const DocumentPtr& doc) {
        static const struct { IO::Format format; const char* suffix; } outputs[] = {
            { IO::Format_OFF, ".off" }, { IO::Format_PLY, ".ply" },
            { IO::Format_OBJ, ".obj" }, { IO::Format_STL, ".stl" },
        };
        for (const auto& out : outputs) {
            const std::string outPath = MayoFuzz::writeTempFile(nullptr, 0, out.suffix);
            if (outPath.empty())
                continue;
            sys->exportItems(
                IO::System::ArgsExport()
                    .setTargetFile(outPath)
                    .setTargetFormat(out.format)
                    .setItem(ApplicationItem{doc})
            );
            unlink(outPath.c_str());
        }
    });
    unlink(path.c_str());
    return 0;
}
