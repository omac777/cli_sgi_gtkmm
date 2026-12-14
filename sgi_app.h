#ifndef SGI_APP_H
#define SGI_APP_H
#include <gtkmm.h>
#include "sgi_app_window.h"

class SgiApp: public Gtk::Application
{
protected:
  SgiApp();

public:
  static Glib::RefPtr<SgiApp> create();

protected:
  void on_activate()  override;
  void on_open(const Gio::Application::type_vec_files& files, const Glib::ustring& hint) override;
  int on_command_line(const Glib::RefPtr<Gio::ApplicationCommandLine>& command_line) override;

  bool m_arg_boolean = false;
  SgiAppWindow* window = nullptr;
  std::vector<std::string> vec_remaining;

  // Frames directory, from --dir/-d or from a positional argument.
  std::string sFramesDir;

private:
  void create_window();
  void on_window_hide(Gtk::Window* window);

  // Validate the directory and, on failure, report why. Returns false when the
  // viewer cannot run.
  bool check_frames_dir();
};

#endif /* SGI_APP_H */
