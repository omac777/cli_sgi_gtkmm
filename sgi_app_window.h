#ifndef SGI_APP_WINDOW_H
#define SGI_APP_WINDOW_H

#include <gtkmm.h>
#include <gtkmm/application.h>
#include <gtkmm/window.h>
#include <gtkmm/eventcontrollerkey.h>
#include <iostream>
#include "sgi_draw_area.h"

class SgiAppWindow: public Gtk::ApplicationWindow
{
public:
  explicit SgiAppWindow(const std::string & thepath_);
  bool on_window_key_pressed(guint keyval, guint keycode, Gdk::ModifierType state);

  SgiDrawArea m_area;
};

#endif /* SGI_APP_WINDOW_H */
