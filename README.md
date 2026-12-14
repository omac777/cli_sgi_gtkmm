# cli_sgi_gtkmm

A fullscreen gtkmm 4 viewer for Silicon Graphics Image (SGI) frame sequences. It is the
C++ counterpart to the Rust viewers in this set: point it at a directory of rendered
frames and it steps through them in order.

The viewer parses the SGI container itself. It links no ImageMagick library and needs no
pixbuf plugin, so a frame opens with one file read rather than a library load.

## Build

Requires gtkmm 4 development headers, a C++17 compiler, and GNU make.

```sh
# Fedora
sudo dnf5 install gtkmm4-devel

make
```

The binary is `./cli_sgi_gtkmm`. Override the compiler or flags if needed:

```sh
make CXX=clang++ CXXFLAGS="-O2 -std=c++17"
```

`make TAGS` builds an Emacs tag index and needs `etags`. It is a separate target, not
part of the default build.

## Usage

```sh
./cli_sgi_gtkmm -d /path/to/frames
./cli_sgi_gtkmm /path/to/frames      # positional form
```

or, as a make target:

```sh
make run DIR=/path/to/frames
```

The frames directory is required and there is no default path. The viewer checks that it
exists and is a directory before opening a window, and reports which frames it found.

| Key | Action |
|---|---|
| Right | Next frame |
| Left | Previous frame |
| Escape | Close |

Frames wrap: stepping past the last frame returns to the first, and stepping before the
first lands on the last.

## Frame selection and ordering

A file counts as a frame when its header starts with the SGI magic number `0x01DA`, not
because of its name. This matters because render pipelines disagree on the suffix: the
same SGI container shows up as `.rgb` from one tool and `.sgi` from another. An extension
check also misfires the other way, since a `.rgb` file can be a headerless raw RGB dump
rather than an SGI container. Anything that fails the magic test is skipped, so notes
files and non-SGI images in the same directory are ignored.

Found frames are sorted with embedded numbers compared by value, so `frame2` precedes
`frame10`. A plain lexical sort would put `frame10` first and scramble the sequence.

## Supported SGI variants

| Property | Supported |
|---|---|
| Storage | uncompressed and run-length encoded |
| Depth | 8-bit and 16-bit per channel |
| Channels | 1 (luminance), 2, 3 (RGB), 4 (RGBA) |
| Dimensions | 1, 2, and 3 |
| Row alignment | even-padded and unpadded odd-width rows |
| Colour maps | rejected with a clear error |

Single- and two-channel frames are shown as luminance. 16-bit samples are scaled to 8-bit
with rounding to nearest. Frames are stored bottom-up in the format, and flipped while
decoding.

These tools were written for 720p rendered frames, which is the shape the decoder is
exercised against; the header bounds check allows anything up to 16384 on a side.

## Structure

| File | Role |
|---|---|
| `cli_sgi_gtkmm.cc` | Entry point |
| `sgi_app.{h,cc}` | `Gtk::Application` subclass; owns the directory argument and the window |
| `sgi_app_window.{h,cc}` | Borderless fullscreen window and the key handler |
| `sgi_draw_area.{h,cc}` | Directory scan, frame ordering, and the draw callback |
| `sgi_loader.{h,cc}` | SGI header parsing, RLE expansion, and pixbuf construction |

`sgi::decode()` is the whole format reader and touches no GUI code, so it can be called
without a display server. `sgi::load()` wraps that result in a `Gdk::Pixbuf`. Frames are
painted at their natural size and centred; the widget reports half-scale content extents.

## Verification

Decoded output was compared byte for byte against ImageMagick's SGI reader across nine
generated 1280x720 fixtures covering 8-bit RGB RLE, 16-bit RGB uncompressed, 8-bit RGBA
RLE, luminance RLE, odd-width rows in both storage types, and 16-bit RGBA uncompressed.
All nine matched exactly. Fixtures were also renamed to `.rgb`, `.sgi`, and no extension
to confirm detection by header rather than suffix. ImageMagick is used only as an external
check on the decoder; nothing in this project links or calls it.

The 16-bit run-length encoding path could not be cross-checked that way, because
ImageMagick neither writes nor reads 16-bit RLE. It was instead checked against a
synthetic file built directly from the format specification, with expected pixels computed
independently.

## Implementation state

- Empty directories and unreadable frames are reported instead of indexing an empty list,
  but the viewer still opens a blank window rather than exiting.
- Frames are decoded whole, one at a time, with no caching of neighbours. Stepping back
  and forth re-decodes.
- The window and draw area are heap-allocated and deleted via the hide signal; the raw
  `SgiAppWindow*` member would benefit from a smart pointer.
- Rendering has not been checked on a physical display; verification covers decoded pixel
  data, file selection, ordering, and argument handling.
- No test suite is included.
