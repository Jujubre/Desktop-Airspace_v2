#include "aircraft/CanadianOperatorNames.h"
#include "text/Utf8.h"
#include <cassert>
#include <cstring>
#include <string>
using namespace micro_radar;
int main(int argc, char** argv) {
  assert(argc == 2);
  const std::string scenario = argv[1];
  const char* damaged = "A ROCLUB DE MONTR AL INC. / MONTREAL FLYING CLUB INC.";
  const char* correct = u8"AÉROCLUB DE MONTRÉAL INC. / MONTREAL FLYING CLUB INC.";
  if (scenario == "c_grtc") {
    const char* restored = operator_names::restore("c0737d", damaged);
    assert(std::string(restored) == correct);
    assert(std::string(operator_names::restore("C0737D", "aroclub de montral inc / Montreal Flying Club Inc")) == correct);
    char displayed[128] {};
    text::copy(displayed, sizeof(displayed), restored);
    assert(std::string(displayed) == correct);
  } else if (scenario == "identity") {
    assert(operator_names::restore("ABC123", damaged) == damaged);
    const char* changed = "NEW OWNER INC.";
    assert(operator_names::restore("C0737D", changed) == changed);
    assert(operator_names::restore("C0737D", "A ROCLUB") == std::string("A ROCLUB"));
    for (const char* bad : {"", "C0", "C0737D0", "~0737D", "C0737Z"})
      assert(operator_names::restore(bad, damaged) == damaged);
    assert(operator_names::restore(nullptr, damaged) == damaged);
    assert(operator_names::restore("C0737D", nullptr) == nullptr);
  } else if (scenario == "registry") {
    uint32_t previous = 0;
    for (const auto& row : operator_names::kAircraft) {
      assert(row.modeS >= previous); previous = row.modeS;
      assert(row.owner < sizeof(operator_names::kNames) / sizeof(operator_names::kNames[0]));
      const auto& name = operator_names::kNames[row.owner];
      assert(operator_names::fingerprint(name.name) == name.fingerprint);
      assert(operator_names::sameName(name.name, name.name));
    }
  } else if (scenario == "unicode") {
    assert(std::string(operator_names::restore("C0737D", correct)) == correct);
    const char* decomposed = u8"AE\u0301ROCLUB DE MONTRE\u0301AL INC.";
    assert(operator_names::restore("C0737D", decomposed) == decomposed);
    const char* unrelated = u8"ÉCOLE DE PILOTAGE DU QUÉBEC";
    assert(operator_names::restore("C0737D", unrelated) == unrelated);
  } else assert(false);
}
