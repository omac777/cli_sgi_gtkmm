#include <cairomm/context.h>
#include <giomm.h>
#include <giomm/resource.h>
#include <gdkmm/general.h>
#include <glibmm.h>
#include <glibmm/fileutils.h>
#include <algorithm>
#include <cctype>
#include <iostream>
#include <string>
#include <filesystem>
#include <vector>
#include "sgi_draw_area.h"
#include "sgi_loader.h"

using namespace std;
namespace fs = std::filesystem;

namespace {

// A frame is an SGI file because of its header, not its name: different render
// pipelines use .rgb and .sgi for the same container.
bool is_sgi_file(const string & path)
{
  sgi::Info info;
  return sgi::probe(path, info);
}

// Compare two strings so that embedded numbers order by value: frame2 before
// frame10. A plain lexical sort would put frame10 first and scramble the
// sequence.
bool natural_less(const string & a, const string & b)
{
  size_t i = 0;
  size_t j = 0;
  while (i < a.size() && j < b.size()) {
    const unsigned char ca = static_cast<unsigned char>(a[i]);
    const unsigned char cb = static_cast<unsigned char>(b[j]);
    if (isdigit(ca) && isdigit(cb)) {
      // Compare the numeric runs as numbers, ignoring leading zeros.
      size_t ia = i;
      size_t jb = j;
      while (ia < a.size() && isdigit(static_cast<unsigned char>(a[ia]))) ++ia;
      while (jb < b.size() && isdigit(static_cast<unsigned char>(b[jb]))) ++jb;
      string na = a.substr(i, ia - i);
      string nb = b.substr(j, jb - j);
      const size_t pa = na.find_first_not_of('0');
      const size_t pb = nb.find_first_not_of('0');
      na = (pa == string::npos) ? "0" : na.substr(pa);
      nb = (pb == string::npos) ? "0" : nb.substr(pb);
      if (na.size() != nb.size()) {
        return na.size() < nb.size();
      }
      if (na != nb) {
        return na < nb;
      }
      i = ia;
      j = jb;
    } else {
      if (ca != cb) {
        return ca < cb;
      }
      ++i;
      ++j;
    }
  }
  return a.size() < b.size();
}

} // namespace

SgiDrawArea::SgiDrawArea(const string & thepath_) {
  set_sgi_files_dir_path(thepath_);
  nDisplayFileIndex = 0;
  scan_directory();
  load_current_frame();

  if (m_image) {
    set_content_width(m_image->get_width()/2);
    set_content_height(m_image->get_height()/2);
  }

  set_draw_func(sigc::mem_fun(*this, &SgiDrawArea::on_draw));
}

SgiDrawArea::~SgiDrawArea()
{
}

void SgiDrawArea::set_sgi_files_dir_path(const string & thepath_) {
  sgi_files_dir_path = thepath_;
}

void SgiDrawArea::scan_directory()
{
  vFileList.clear();
  nEndDisplayIndex = -1;

  std::error_code ec;
  if (!fs::exists(sgi_files_dir_path, ec) || !fs::is_directory(sgi_files_dir_path, ec)) {
    std::cerr << "Not a directory: " << sgi_files_dir_path << std::endl;
    return;
  }

  for (const auto & entry : fs::directory_iterator(sgi_files_dir_path, ec)) {
    if (ec) {
      std::cerr << "Directory read error in " << sgi_files_dir_path << ": " << ec.message() << std::endl;
      break;
    }
    if (!entry.is_regular_file()) {
      continue;
    }
    const string full = entry.path().string();
    if (is_sgi_file(full)) {
      vFileList.push_back(full);
    }
  }

  sort(vFileList.begin(), vFileList.end(), natural_less);

  if (vFileList.empty()) {
    std::cerr << "No SGI images found in: " << sgi_files_dir_path << std::endl;
    return;
  }

  // Size is checked above, so this cannot underflow into a huge index.
  nEndDisplayIndex = static_cast<int>(vFileList.size()) - 1;
}

void SgiDrawArea::load_current_frame()
{
  if (vFileList.empty()) {
    m_image.reset();
    return;
  }

  try {
    std::cout << "nDisplayFileIndex:<<" << nDisplayFileIndex << ">> " << vFileList[nDisplayFileIndex] << std::endl;
    // gdk-pixbuf has no SGI loader on this platform, so decode the frame here.
    std::string err;
    m_image = sgi::load(vFileList[nDisplayFileIndex], err);
    if (!m_image) {
      std::cerr << "Failed to load " << vFileList[nDisplayFileIndex] << ": " << err << std::endl;
    }
  }
  catch(const Glib::FileError& ex) {
    std::cerr << "Glib::FileError: " << ex.what() << std::endl;
  }
  catch(const Gdk::PixbufError& ex) {
    std::cerr << "PixbufError: " << ex.what() << std::endl;
  }
}

void SgiDrawArea::next()
{
  if (vFileList.empty()) {
    return;
  }

  if(nDisplayFileIndex >= nEndDisplayIndex) {
    nDisplayFileIndex = 0;
  } else {
    nDisplayFileIndex++;
  }

  load_current_frame();
  queue_draw();
}

void SgiDrawArea::prev()
{
  if (vFileList.empty()) {
    return;
  }

  if(nDisplayFileIndex <= 0) {
    nDisplayFileIndex = nEndDisplayIndex;
  } else {
    nDisplayFileIndex--;
  }

  load_current_frame();
  queue_draw();
}

void SgiDrawArea::on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height)
{
  if (!m_image)
    return;

  Gdk::Cairo::set_source_pixbuf(cr, m_image,
    (width - m_image->get_width())/2, (height - m_image->get_height())/2);
  cr->paint();
}
