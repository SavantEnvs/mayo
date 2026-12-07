// libFuzzer harness: binary glTF import through Mayo's OCC wrappers, then OBJ + glTF export.
// The input is written to a temp ".glb" file and imported with IO::System::importInDocument()
// (OccFactoryReader -> io_occ_gltf_reader over io_occ_base_mesh.cpp, incl. the instance-scaling
// fix-up of upstream 74f4079d2c). A successful import is exported again through io_occ_obj_writer
// and io_occ_gltf_writer to temp files.
// glTF only on purpose: OBJ input goes through OCCT's own RWObj_Reader (uninstrumented Debian
// libTKDEOBJ), whose crashes drowned this target; OBJ import stays covered by fuzz_any_import_export.
#include "fuzz_common.h"
#include "io_occ/io_occ.h"

#include <memory>

static Mayo::IO::System* ioSystem()
{
    using namespace Mayo;
    static IO::System* sys = [] {
        auto* s = new IO::System;
        s->addFactoryReader(std::make_unique<IO::OccFactoryReader>());
        s->addFactoryWriter(std::make_unique<IO::OccFactoryWriter>());
        return s;
    }();
    return sys;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    using namespace Mayo;
    const std::string path = MayoFuzz::writeTempFile(data, size, ".glb");
    if (path.empty())
        return 0;
    IO::System* sys = ioSystem();
    MayoFuzz::importAndThen(*sys, path, [sys](const DocumentPtr& doc) {
        static const struct { IO::Format format; const char* suffix; } outputs[] = {
            { IO::Format_OBJ, ".obj" }, { IO::Format_GLTF, ".glb" },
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
