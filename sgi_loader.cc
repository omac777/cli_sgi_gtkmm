#include "sgi_loader.h"

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <vector>

namespace sgi {
namespace {

constexpr uint16_t kMagic = 0x01DA;
constexpr size_t kHeaderSize = 512;
constexpr int kMaxDimension = 16384;  // 720p frames need far less than this

// Header field byte offsets. SGI files are big-endian throughout.
enum Offset {
  kOffStorage = 2,
  kOffBpc = 3,
  kOffDimension = 4,
  kOffXsize = 6,
  kOffYsize = 8,
  kOffZsize = 10,
  kOffPixmin = 12,
  kOffPixmax = 14,
  kOffName = 18,    // 80 bytes
  kOffMap = 98,     // 4 bytes; nonzero means an indexed-colour image
};

uint16_t be16(const uint8_t * p)
{
  return static_cast<uint16_t>((static_cast<uint16_t>(p[0]) << 8) | p[1]);
}

uint32_t be32(const uint8_t * p)
{
  return (static_cast<uint32_t>(p[0]) << 24) | (static_cast<uint32_t>(p[1]) << 16) |
         (static_cast<uint32_t>(p[2]) << 8) | static_cast<uint32_t>(p[3]);
}

// SGI scanlines are 2-byte aligned, so an odd row length gains a pad byte.
size_t pad_even(size_t n)
{
  return (n + 1) & ~static_cast<size_t>(1);
}

bool read_header(const std::vector<uint8_t> & buf, Info & info, std::string & error)
{
  if (buf.size() < kHeaderSize) {
    error = "file shorter than the 512-byte SGI header";
    return false;
  }
  if (be16(buf.data()) != kMagic) {
    error = "not an SGI file (magic is not 0x01DA)";
    return false;
  }

  const uint8_t storage = buf[kOffStorage];
  const uint8_t bpc = buf[kOffBpc];

  info.width = be16(buf.data() + kOffXsize);
  info.height = be16(buf.data() + kOffYsize);
  info.channels = be16(buf.data() + kOffZsize);
  info.bytes_per_channel = bpc;
  info.compressed = (storage != 0);

  if (info.width <= 0 || info.height <= 0) {
    error = "header claims a zero-sized image";
    return false;
  }
  if (info.width > kMaxDimension || info.height > kMaxDimension) {
    error = "header claims an implausibly large image";
    return false;
  }
  if (info.channels < 1 || info.channels > 4) {
    error = "unsupported channel count " + std::to_string(info.channels);
    return false;
  }
  if (bpc != 1 && bpc != 2) {
    error = "unsupported " + std::to_string(bpc) + " bytes per channel";
    return false;
  }
  if (storage > 1) {
    error = "unsupported compression type " + std::to_string(storage);
    return false;
  }
  // dimension 1 is a single scanline, 2 a stack of scanlines, 3 volume data.
  const uint16_t dim = be16(buf.data() + kOffDimension);
  if (dim < 1 || dim > 3) {
    error = "unsupported dimension " + std::to_string(dim);
    return false;
  }
  if (be32(buf.data() + kOffMap) != 0) {
    error = "indexed-colour images are not supported";
    return false;
  }

  return true;
}

// Expand one run-length encoded byte stream into up to `want` bytes.
//
// Each control byte packs a count in bits 0-6 and the mode in bit 7: set means
// "copy the next count bytes verbatim", clear means "repeat the next byte count
// times". A zero control byte ends the row.
bool decode_rle(const uint8_t * data, size_t avail, size_t want, std::vector<uint8_t> & out)
{
  out.clear();
  out.reserve(want);

  size_t pos = 0;
  while (pos < avail && out.size() < want) {
    const uint8_t control = data[pos];
    ++pos;
    if (control == 0) {
      break;  // end of row
    }
    const size_t count = control & 0x7F;
    const bool literal = (control & 0x80) != 0;

    if (literal) {
      if (pos + count > avail) {
        return false;
      }
      out.insert(out.end(), data + pos, data + pos + count);
      pos += count;
    } else {
      if (pos + 1 > avail) {
        return false;
      }
      out.insert(out.end(), count, data[pos]);
      pos += 1;
    }
  }

  // Flat trailing areas are sometimes left implicit; treat them as black.
  if (out.size() < want) {
    out.resize(want, 0);
  } else if (out.size() > want) {
    out.resize(want);
  }
  return true;
}

// Scale a stored sample to 8 bits.
//
// The header's pixmin/pixmax describe the range the samples occupy. Two cases
// need care:
//  - 8-bit samples already are 0-255, so only a genuinely narrower declared
//    range needs rescaling.
//  - 16-bit samples most often leave pixmin/pixmax at 0, meaning "unspecified".
//    The full 0-65535 range then maps onto 0-255.
// Rounding to nearest rather than truncating keeps 16-bit output within one
// step of what other decoders produce.
uint8_t scale_to_8bit(uint32_t value, uint32_t pixmin, uint32_t pixmax, int bpc)
{
  const uint32_t span = pixmax > pixmin ? pixmax - pixmin : 0u;

  if (bpc == 2) {
    if (span == 0u || span >= 65280u) {
      // Full-range 16-bit to 8-bit: value * 255 / 65535, rounded.
      return static_cast<uint8_t>((value * 255u + 32767u) / 65535u);
    }
    if (value <= pixmin) {
      return 0;
    }
    const uint64_t scaled = (static_cast<uint64_t>(value - pixmin) * 255u + span / 2u) / span;
    return static_cast<uint8_t>(scaled > 255u ? 255u : scaled);
  }

  if (span >= 1u && span < 255u) {
    if (value <= pixmin) {
      return 0;
    }
    const uint64_t scaled = (static_cast<uint64_t>(value - pixmin) * 255u + span / 2u) / span;
    return static_cast<uint8_t>(scaled > 255u ? 255u : scaled);
  }
  return static_cast<uint8_t>(value > 255u ? 255u : value);
}

uint32_t sample_at(const uint8_t * row, size_t index, int bpc)
{
  if (bpc == 2) {
    return be16(row + index * 2);
  }
  return row[index];
}

bool read_whole_file(const std::string & path, std::vector<uint8_t> & buf, std::string & error)
{
  std::ifstream f(path, std::ios::binary);
  if (!f) {
    error = "cannot open file";
    return false;
  }
  f.seekg(0, std::ios::end);
  const std::streamoff file_size = f.tellg();
  f.seekg(0, std::ios::beg);
  if (file_size <= 0 || static_cast<uint64_t>(file_size) > (2ull << 30)) {
    error = "file size looks wrong";
    return false;
  }

  buf.resize(static_cast<size_t>(file_size));
  f.read(reinterpret_cast<char *>(buf.data()), file_size);
  if (f.gcount() != file_size) {
    error = "short read";
    return false;
  }
  return true;
}

}  // namespace

bool probe(const std::string & path, Info & info)
{
  std::string ignored;
  return probe(path, info, ignored);
}

bool probe(const std::string & path, Info & info, std::string & error)
{
  std::ifstream f(path, std::ios::binary);
  if (!f) {
    error = "cannot open file";
    return false;
  }
  std::vector<uint8_t> buf(kHeaderSize);
  f.read(reinterpret_cast<char *>(buf.data()), kHeaderSize);
  if (f.gcount() < static_cast<std::streamsize>(kHeaderSize)) {
    error = "truncated header";
    return false;
  }
  return read_header(buf, info, error);
}

bool decode(const std::string & path, Frame & frame, std::string & error)
{
  std::vector<uint8_t> buf;
  if (!read_whole_file(path, buf, error)) {
    return false;
  }

  Info info;
  if (!read_header(buf, info, error)) {
    return false;
  }

  const int width = info.width;
  const int height = info.height;
  const int channels = info.channels;
  const int bpc = info.bytes_per_channel;
  const uint32_t pixmin = be16(buf.data() + kOffPixmin);
  const uint32_t pixmax = be16(buf.data() + kOffPixmax);

  // Decode every channel into a full 8-bit plane first, so both storage
  // layouts share one composition step.
  const size_t plane_pixels = static_cast<size_t>(width) * static_cast<size_t>(height);
  std::vector<uint8_t> planes(static_cast<size_t>(channels) * plane_pixels, 0);

  if (info.compressed) {
    const size_t entries = static_cast<size_t>(height) * static_cast<size_t>(channels);
    const size_t offsets_start = kHeaderSize;
    const size_t lengths_start = offsets_start + entries * 4;
    if (buf.size() < lengths_start + entries * 4) {
      error = "truncated RLE tables";
      return false;
    }

    std::vector<uint8_t> bytes;
    for (int c = 0; c < channels; ++c) {
      for (int y = 0; y < height; ++y) {
        const size_t entry = static_cast<size_t>(c) * static_cast<size_t>(height) + static_cast<size_t>(y);
        const size_t offset = be32(buf.data() + offsets_start + entry * 4);
        const size_t length = be32(buf.data() + lengths_start + entry * 4);
        if (offset >= buf.size()) {
          error = "RLE offset past end of file";
          return false;
        }
        const size_t avail = std::min(length, buf.size() - offset);
        // A 16-bit RLE row is split into byte planes: the width high bytes
        // followed by the width low bytes, not interleaved pairs. So the stream
        // carries twice as many bytes as pixels.
        const size_t want = static_cast<size_t>(width) * static_cast<size_t>(bpc);
        if (!decode_rle(buf.data() + offset, avail, want, bytes)) {
          error = "malformed RLE scanline";
          return false;
        }

        // SGI row 0 is the bottom of the image.
        const size_t dst_row = static_cast<size_t>(height - 1 - y);
        uint8_t * out = planes.data() + static_cast<size_t>(c) * plane_pixels + dst_row * width;
        if (bpc == 2) {
          for (int x = 0; x < width; ++x) {
            const uint32_t v = (static_cast<uint32_t>(bytes[x]) << 8) | bytes[width + x];
            out[x] = scale_to_8bit(v, pixmin, pixmax, bpc);
          }
        } else {
          for (int x = 0; x < width; ++x) {
            out[x] = scale_to_8bit(bytes[x], pixmin, pixmax, bpc);
          }
        }
      }
    }
  } else {
    // The spec pads each scanline to an even byte count, but writers are not
    // consistent about it: some leave an odd-length 8-bit row unpadded.
    // Pick the stride that matches the data the file actually contains, and
    // prefer the padded form when both fit.
    const size_t unpadded = static_cast<size_t>(width) * static_cast<size_t>(bpc);
    const size_t padded = pad_even(unpadded);
    const size_t total_rows = static_cast<size_t>(height) * static_cast<size_t>(channels);
    const size_t data_available = buf.size() - kHeaderSize;

    size_t row_bytes = padded;
    if (padded * total_rows > data_available && unpadded * total_rows <= data_available) {
      row_bytes = unpadded;
    }

    const size_t plane_bytes = row_bytes * static_cast<size_t>(height);
    if (buf.size() < kHeaderSize + plane_bytes * static_cast<size_t>(channels)) {
      error = "file too small for the header's uncompressed image data";
      return false;
    }

    for (int c = 0; c < channels; ++c) {
      const uint8_t * src = buf.data() + kHeaderSize + static_cast<size_t>(c) * plane_bytes;
      uint8_t * out = planes.data() + static_cast<size_t>(c) * plane_pixels;
      for (int y = 0; y < height; ++y) {
        const uint8_t * row = src + static_cast<size_t>(y) * row_bytes;
        // SGI row 0 is the bottom of the image.
        uint8_t * dst = out + static_cast<size_t>(height - 1 - y) * width;
        for (int x = 0; x < width; ++x) {
          dst[x] = scale_to_8bit(sample_at(row, static_cast<size_t>(x), bpc), pixmin, pixmax, bpc);
        }
      }
    }
  }

  const uint8_t * p0 = planes.data();
  const uint8_t * p1 = channels > 1 ? planes.data() + plane_pixels : nullptr;
  const uint8_t * p2 = channels > 2 ? planes.data() + plane_pixels * 2 : nullptr;
  const uint8_t * p3 = channels > 3 ? planes.data() + plane_pixels * 3 : nullptr;

  // Emit three or four channels; a one- or two-channel frame is luminance and
  // becomes grey. Alpha is left straight (not premultiplied) here so the core
  // decoder stays independent of any display library's conventions.
  const bool has_alpha = (channels == 2 || channels == 4);
  const int out_channels = has_alpha ? 4 : 3;

  frame.width = width;
  frame.height = height;
  frame.channels = out_channels;
  frame.pixels.assign(plane_pixels * static_cast<size_t>(out_channels), 0);
  uint8_t * dst = frame.pixels.data();

  for (size_t i = 0; i < plane_pixels; ++i) {
    const uint8_t r = p0[i];
    const uint8_t g = p2 ? p1[i] : r;
    const uint8_t b = p2 ? p2[i] : r;
    dst[i * out_channels + 0] = r;
    dst[i * out_channels + 1] = g;
    dst[i * out_channels + 2] = b;
    if (has_alpha) {
      dst[i * out_channels + 3] = channels == 4 ? p3[i] : p1[i];
    }
  }

  return true;
}

Glib::RefPtr<Gdk::Pixbuf> load(const std::string & path, std::string & error)
{
  Frame frame;
  if (!decode(path, frame, error)) {
    return nullptr;
  }

  const bool has_alpha = (frame.channels == 4);
  Glib::RefPtr<Gdk::Pixbuf> pixbuf =
      Gdk::Pixbuf::create(Gdk::Colorspace::RGB, has_alpha, 8, frame.width, frame.height);
  if (!pixbuf) {
    error = "could not allocate pixbuf";
    return nullptr;
  }

  const int rowstride = pixbuf->get_rowstride();
  guint8 * pixels = pixbuf->get_pixels();
  const uint8_t * src = frame.pixels.data();

  for (int y = 0; y < frame.height; ++y) {
    const uint8_t * srow = src + static_cast<size_t>(y) * frame.width * frame.channels;
    guint8 * drow = pixels + static_cast<size_t>(y) * rowstride;
    if (!has_alpha) {
      // RGB in, RGB out: a straight row copy.
      std::copy(srow, srow + static_cast<size_t>(frame.width) * 3, drow);
      continue;
    }
    for (int x = 0; x < frame.width; ++x) {
      const uint8_t * s = srow + static_cast<size_t>(x) * 4;
      guint8 * d = drow + static_cast<size_t>(x) * 4;
      const guint8 a = s[3];
      // GdkPixbuf expects premultiplied pixels.
      d[0] = static_cast<guint8>((s[0] * a) / 255);
      d[1] = static_cast<guint8>((s[1] * a) / 255);
      d[2] = static_cast<guint8>((s[2] * a) / 255);
      d[3] = a;
    }
  }

  return pixbuf;
}

}  // namespace sgi
