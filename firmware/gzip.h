#pragma once

#include <memory>
#include <string_view>
#include <miniz.h>
#include <esp_rom_crc.h>

namespace board {
inline bool request_gzip = true;

// Decode a single gzip member. Keep the ROM inflater's workspace off the task stack.
inline bool decode_departures(std::string_view &body, std::unique_ptr<uint8_t[]> &storage) {
  const auto *p = reinterpret_cast<const uint8_t *>(body.data());
  if (body.size() < 2 || p[0] != 0x1f || p[1] != 0x8b) return true;
  if (body.size() < 20 || p[2] != 8 || (p[3] & 0xe0)) return false;
  const size_t end = body.size() - 8;
  auto le16 = [&](size_t i) { return unsigned(p[i]) | (unsigned(p[i+1]) << 8); };
  auto le32 = [&](size_t i) { return le16(i) | (le16(i+2) << 16); };
  size_t pos = 10;
  if (p[3] & 4) pos += 2 + le16(pos);
  for (unsigned flag : {8u, 16u}) {
    if (!(p[3] & flag)) continue;
    while (pos < end && p[pos]) ++pos;
    ++pos;
  }
  if (p[3] & 2) {
    if (pos + 2 >= end || (esp_rom_crc32_le(0, p, pos) & 0xffff) != le16(pos)) return false;
    pos += 2;
  }
  const size_t size = le32(end + 4);
  if (pos >= end || !size || size > 524288) return false;
  storage.reset(new (std::nothrow) uint8_t[size]);
  std::unique_ptr<tinfl_decompressor> state(new (std::nothrow) tinfl_decompressor);
  if (!storage || !state) return false;
  tinfl_init(state.get());
  size_t in = end - pos, out = size;
  auto *data = storage.get();
  if (tinfl_decompress(state.get(), p + pos, &in, data, data, &out,
                       TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF) != TINFL_STATUS_DONE ||
      in != end - pos || out != size || esp_rom_crc32_le(0, data, size) != le32(end)) return false;
  body = {reinterpret_cast<const char *>(data), size};
  return true;
}
}  // namespace board
