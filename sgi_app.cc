#include "sgi_app.h"
#include "sgi_app_window.h"
#include <filesystem>
#include <iostream>
using namespace std;
namespace fs = std::filesystem;

SgiApp::SgiApp()
: Gtk::Application("org.dma.cli_sgi_gtkmm", Gio::Application::Flags::HANDLES_OPEN | Gio::Application::Flags::HANDLES_COMMAND_LINE)  
{
  Glib::set_application_name("cli_sgi_gtkmm");

  // The directory holding the image sequence, as a named option or a positional path.
  add_main_option_entry(Gio::Application::OptionType::FILENAME, "dir", 'd',
    "Directory containing the SGI image sequence to display", "DIR");
  add_main_option_entry(Gio::Application::OptionType::FILENAME_VECTOR, G_OPTION_REMAINING);
}

Glib::RefPtr<SgiApp> SgiApp::create()
{
  return Glib::make_refptr_for_instance<SgiApp>( new SgiApp() );
}

bool SgiApp::check_frames_dir()
{
  std::error_code ec;
  if (sFramesDir.empty()) {
    return false;
  }
  if (!fs::exists(sFramesDir, ec) || !fs::is_directory(sFramesDir, ec)) {
    std::cerr << "Not a directory: " << sFramesDir << std::endl;
    return false;
  }
  return true;
}

void SgiApp::create_window() {
  if (!check_frames_dir()) {
    std::cerr << "Usage: cli_sgi_gtkmm [-d DIR | DIR]  (see --help)" << std::endl;
    return;
  }

  std::cout << "create_window sgi dir path:<<" << sFramesDir << ">>" << std::endl;
  window = new SgiAppWindow(sFramesDir);

  add_window(*window);
  window->signal_hide().connect(sigc::bind(sigc::mem_fun(*this, &SgiApp::on_window_hide), window));
  window->show();
}

void SgiApp::on_window_hide(Gtk::Window* window)
{
  delete window;
  this->window = nullptr;
}

void SgiApp::on_activate()
{
  create_window();
}

void SgiApp::on_open(const Gio::Application::type_vec_files& files, const Glib::ustring& /*hint*/)
{
  // A directory given as a plain path arrives here instead of on_command_line.
  if (!files.empty()) {
    sFramesDir = files[0]->get_path();
  }
  activate();
}

template <typename T_ArgType>
static bool get_arg_value(const Glib::RefPtr<Glib::VariantDict>& options, const Glib::ustring& arg_name, T_ArgType& arg_value, bool report_missing)
{
  arg_value = T_ArgType();
  if(options->lookup_value(arg_name, arg_value))
  {
    return true;
  }
  else if (report_missing)
  {
    auto gvariant = g_variant_dict_lookup_value(options->gobj(), arg_name.c_str(), nullptr);
    if(!gvariant)
    {
      std::cerr << "The \"" << arg_name << "\" value was not in the options VariantDict." << std::endl;
    }
    else
    {
      std::cerr <<
        "The \"" << arg_name <<"\" value was of type " << g_variant_get_type_string(gvariant) <<
        " instead of " << Glib::Variant<T_ArgType>::variant_type().get_string() << std::endl;
    }
  }

  return false;
}

int SgiApp::on_command_line(const Glib::RefPtr<Gio::ApplicationCommandLine>& command_line)
{
  const auto options = command_line->get_options_dict();
  if(!options) {
    std::cerr << G_STRFUNC << ": options is null." << std::endl;
  }

  // An unset optional key is normal here, so do not report it as missing.
  std::string dir_option;
  get_arg_value(options, "dir", dir_option, false);
  get_arg_value(options, G_OPTION_REMAINING, vec_remaining, false);

  // -d/--dir wins over a positional path so both forms stay supported.
  if (!dir_option.empty()) {
    sFramesDir = dir_option;
  } else if (!vec_remaining.empty()) {
    sFramesDir = vec_remaining[0];
  } else {
    command_line->printerr("Please specify the SGI image sequence directory with -d DIR or as a path argument.\n");
    activate();
    return EXIT_SUCCESS;
  }

  activate();  
  return EXIT_SUCCESS;
}
