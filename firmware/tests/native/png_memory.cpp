#include "third_party/lodepng/lodepng.h"
#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>
#include <vector>

static std::map<void*, size_t> allocations;
static size_t live = 0, peak = 0;
void* lodepng_malloc(size_t size) {
  void* p = std::malloc(size);
  if (p) { allocations[p] = size; live += size; peak = std::max(peak, live); }
  return p;
}
void lodepng_free(void* p) {
  if (p) { live -= allocations.at(p); allocations.erase(p); std::free(p); }
}
void* lodepng_realloc(void* p, size_t size) {
  const size_t old = p ? allocations.at(p) : 0;
  void* next = std::realloc(p, size);
  if (next) {
    allocations.erase(p); allocations[next] = size;
    live = live - old + size; peak = std::max(peak, live);
  }
  return next;
}
static std::vector<unsigned char> read(const char* path) {
  std::ifstream input(path, std::ios::binary);
  return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}
int main(int argc, char** argv) {
  assert(argc == 5);
  const auto png = read(argv[1]), expected = read(argv[2]);
  LodePNGState state;
  lodepng_state_init(&state);
  unsigned w = 0, h = 0;
  assert(lodepng_inspect(&w, &h, &state, png.data(), png.size()) == 0);
  state.decoder.color_convert = 0;
  unsigned char* pixels = nullptr;
  const unsigned error = lodepng_decode(&pixels, &w, &h, &state, png.data(), png.size());
  assert(error == static_cast<unsigned>(std::atoi(argv[3])));
  if (!error) {
    assert(lodepng_get_raw_size(w, h, &state.info_raw) == expected.size());
    assert(std::equal(expected.begin(), expected.end(), pixels));
  }
  assert(peak < static_cast<size_t>(std::atol(argv[4])));
  lodepng_free(pixels);
  lodepng_state_cleanup(&state);
  assert(live == 0 && allocations.empty());
}
