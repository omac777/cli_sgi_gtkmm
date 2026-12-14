#ifndef SGI_LOADER_H
#define SGI_LOADER_H

#include <gdkmm/pixbuf.h>
#include <cstdint>
#include <string>
#include <vector>

// Decoding SGI files through gdk-pixbuf is not an option on most Linux
// distributions: they ship no SGI loader, so Gdk::Pixbuf::create_from_file()
// rejects every frame. These helpers read the SGI container directly.
namespace sgi {

// What the 512-byte header claims, after basic sanity checks.
struct Info {
  int width = 0;
  int height = 0;
  int channels = 0;  // 1 luminance, 2 luminance+alpha, 3 RGB, 4 RGBA
  int bytes_per_channel = 0;  // 1 for 8-bit frames, 2 for 16-bit frames
  bool compressed = false;    // run-length encoded rather than stored raw
};

// True when the file starts with the SGI magic number 0x01DA.
//
// Testing the magic rather than the extension matters: render pipelines disagree
// on the suffix, with .rgb and .sgi both carrying the same container. A plain
// .rgb file can also be a headerless raw RGB dump, which the magic test
// correctly rejects.
//
// `info` is provided for callers that want the dimensions; it stays default
// constructed when this returns false.
bool probe(const std::string & path, Info & info);

// As probe(), but reports why the file was rejected.
bool probe(const std::string & path, Info & info, std::string & error);

// Decoded 8-bit pixels, tightly packed with no row padding.
struct Frame {
  int width = 0;
  int height = 0;
  int channels = 3;        // 3 for RGB, 4 for RGBA
  std::vector<uint8_t> pixels;
};

// Decode a frame into plain 8-bit memory, with no GUI involvement. This is the
// core of the loader and the part that can run without a display server.
bool decode(const std::string & path, Frame & frame, std::string & error);

// Decode a frame and wrap the result as a pixbuf. Needs an initialised GUI
// library, unlike decode(). Returns empty and sets `error` on failure.
Glib::RefPtr<Gdk::Pixbuf> load(const std::string & path, std::string & error);

}  // namespace sgi

#endif  // SGI_LOADER_H
