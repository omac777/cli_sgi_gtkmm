#include <gtkmm/application.h>
#include <gtkmm/window.h>
#include <gtkmm/eventcontrollerkey.h>
#include <iostream>
#include "sgi_app_window.h"

SgiAppWindow::SgiAppWindow(const std::string & thepath_): m_area(thepath_) { 
  set_title("cli_sgi_gtkmm");
  set_default_size(1920,1080);
  hide();
  fullscreen();
  set_decorated(false);
  set_focusable(true);
  set_child(m_area);

  auto controller = Gtk::EventControllerKey::create();
  controller->signal_key_pressed().connect(sigc::mem_fun(*this, &SgiAppWindow::on_window_key_pressed), false);
  add_controller(controller);  
}

bool SgiAppWindow::on_window_key_pressed(guint keyval, guint, Gdk::ModifierType state) {
  Glib::ustring sKeyVal = Glib::ustring( std::to_string( (unsigned int)keyval) );
  
  switch(keyval) {
  case 65363:
    std::cout<<"key pressed: "<< sKeyVal << std::endl;
    m_area.next();
    return true;
    break;
  case 65361:
    std::cout<<"key pressed: "<< sKeyVal << std::endl;
    m_area.prev();
    return true;
    break;
  case GDK_KEY_Escape:
    std::cout<<"key pressed: "<< sKeyVal << std::endl;    
    hide();
    return true;
    break;
  }

  return false;
}
