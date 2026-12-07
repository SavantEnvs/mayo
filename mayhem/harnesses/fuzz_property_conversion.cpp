// libFuzzer harness: PropertyValueConversion::fromVariant() (src/base/property_value_conversion.cpp),
// the public deserializer Mayo uses to load every setting/IO parameter from its string form
// (settings INI values, mayo-conv --use-settings, IO parameters). The first input byte picks a
// builtin property type (property_builtins.h / property_enumeration.h) and how the rest of the
// input is presented (std::string or byte-array Variant); then fromVariant() parses it and, if it
// was accepted, toVariant() serializes it back (round trip), as tests/test_base_PropertyValue-
// ConversionVariant.cpp does. A fresh property + converter is built per input.
#include "base/property_builtins.h"
#include "base/property_enumeration.h"
#include "base/property_value_conversion.h"

#include <Standard_Failure.hxx>

#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <vector>

namespace {

using namespace Mayo;

enum class FuzzColor { Bleu, Blanc, Rouge };

template<typename T> std::unique_ptr<Property> make() { return std::make_unique<T>(nullptr, TextId{}); }

std::unique_ptr<Property> makeProperty(unsigned sel)
{
    switch (sel % 22) {
    case 0: return make<PropertyBool>();
    case 1: return make<PropertyInt>();
    case 2: return make<PropertyDouble>();
    case 3: return make<PropertyString>();
    case 4: return make<PropertyCheckState>();
    case 5: return make<PropertyOccPnt>();
    case 6: return make<PropertyOccVec>();
    case 7: return make<PropertyOccTrsf>();
    case 8: return make<PropertyOccColor>();
    case 9: return make<PropertyFilePath>();
    case 10: return make<PropertyLength>();
    case 11: return make<PropertyArea>();
    case 12: return make<PropertyVolume>();
    case 13: return make<PropertyMass>();
    case 14: return make<PropertyTime>();
    case 15: return make<PropertyAngle>();
    case 16: return make<PropertyVelocity>();
    case 17: return make<PropertyDensity>();
    case 18: return make<PropertyEnum<FuzzColor>>();
    case 19: return make<PropertyOccVec>();
    case 20: return make<PropertyOccPnt>();
    default: return make<PropertyOccColor>();
    }
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    if (size < 1)
        return -1;
    const unsigned sel = data[0];
    const std::string text(reinterpret_cast<const char*>(data + 1), size - 1);
    try {
        std::unique_ptr<Property> prop = makeProperty(sel & 0x7f);
        PropertyValueConversion conv;
        PropertyValueConversion::Variant variant;
        if (sel & 0x80)
            variant = PropertyValueConversion::Variant{std::vector<uint8_t>(text.begin(), text.end())};
        else
            variant = PropertyValueConversion::Variant{text};
        if (conv.fromVariant(prop.get(), variant)) {
            const PropertyValueConversion::Variant back = conv.toVariant(*prop);
            PropertyValueConversion conv2;
            conv2.fromVariant(prop.get(), back);
        }
    } catch (const Standard_Failure&) {
    } catch (const std::exception&) {
    }
    return 0;
}
