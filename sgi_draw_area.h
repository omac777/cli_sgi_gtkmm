#ifndef SGI_DRAW_AREA_H
#define SGI_DRAW_AREA_H

#include <gtkmm/drawingarea.h>
#include <gdkmm/pixbuf.h>
#include <string>
#include <vector>

class SgiDrawArea : public Gtk::DrawingArea
{
public:
  explicit SgiDrawArea(const std::string & thepath_);
  virtual ~SgiDrawArea();
  void next();
  void prev();
  void set_sgi_files_dir_path(const std::string & thepath_);

  // Number of image files found in the directory, after filtering and sorting.
  std::size_t frame_count() const { return vFileList.size(); }

protected:
  void on_draw(const Cairo::RefPtr<Cairo::Context>& cr, int width, int height);

  // Collect the image sequence from the directory: only SGI files, in frame order.
  void scan_directory();
  void load_current_frame();

  Glib::RefPtr<Gdk::Pixbuf> m_image;
  int nDisplayFileIndex;
  int nEndDisplayIndex;
  std::vector<std::string> vFileList;
  std::string sgi_files_dir_path;
};

#endif // SGI_DRAW_AREA_H
