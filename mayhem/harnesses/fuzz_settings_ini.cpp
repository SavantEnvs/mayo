// libFuzzer harness: Mayo application settings loaded from an INI file.
// The input is written to a temp ".ini" file and loaded the way Mayo loads its settings:
// QSettingsStorage(path, QSettings::IniFormat) (src/qtbackend/qsettings_storage.cpp) handed to
// Settings::loadFrom() for the AppModule settings (src/app/app_module*.cpp), which routes every
// value through AppModule's PropertyValueConversion::fromVariant() override — including the
// recentFiles byte-array deserializer (src/app/recent_files.cpp, upstream fix b426b8c681) and the
// base conversions (upstream fix 28c278c02f). mayo-conv --use-settings does this with the
// application/graphics groups excluded; the GUI app loads every group from its INI-format
// settings file, so this harness loads all groups (no exclusion predicate).
// AppModule is a process singleton: as in mayo-conv, settings()->resetAll() restores every
// setting to its default before each load, so each input starts from the same state.
#include "app/app_module.h"
#include "app/app_module_properties.h"
#include "base/io_system.h"
#include "base/settings.h"
#include "io_dxf/io_dxf.h"
#include "io_occ/io_occ.h"
#include "io_off/io_off_reader.h"
#include "io_off/io_off_writer.h"
#include "io_ply/io_ply_reader.h"
#include "io_ply/io_ply_writer.h"
#include "qtbackend/qsettings_storage.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QString>
#include <Standard_Failure.hxx>

#include <cstdint>
#include <cstdlib>
#include <exception>
#include <memory>
#include <string>
#include <unistd.h>

#include "fuzz_common.h"

static Mayo::AppModule* appModule()
{
    using namespace Mayo;
    static AppModule* mod = [] {
        static int argc = 1;
        static char arg0[] = "fuzz_settings_ini";
        static char* argv[] = { arg0, nullptr };
        static QCoreApplication qtApp(argc, argv);
        AppModule* m = AppModule::get();
        // Register I/O objects and bind their parameters as settings, like src/cli/main.cpp
        IO::System* ioSystem = m->ioSystem();
        ioSystem->addFactoryReader(std::make_unique<IO::DxfFactoryReader>());
        ioSystem->addFactoryReader(std::make_unique<IO::OccFactoryReader>());
        ioSystem->addFactoryReader(std::make_unique<IO::OffFactoryReader>());
        ioSystem->addFactoryReader(std::make_unique<IO::PlyFactoryReader>());
        ioSystem->addFactoryWriter(std::make_unique<IO::OccFactoryWriter>());
        ioSystem->addFactoryWriter(std::make_unique<IO::OffFactoryWriter>());
        ioSystem->addFactoryWriter(std::make_unique<IO::PlyFactoryWriter>());
        IO::addPredefinedFormatProbes(ioSystem);
        m->properties()->IO_bindParameters(ioSystem);
        return m;
    }();
    return mod;
}

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    using namespace Mayo;
    AppModule* mod = appModule();
    const std::string path = MayoFuzz::writeTempFile(data, size, ".ini");
    if (path.empty())
        return 0;
    try {
        mod->settings()->resetAll();
        QSettingsStorage fileSettings(QString::fromStdString(path), QSettings::IniFormat);
        mod->settings()->loadFrom(fileSettings);
    } catch (const Standard_Failure&) {
    } catch (const std::exception&) {
    }
    unlink(path.c_str());
    return 0;
}
