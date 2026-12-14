#include <gtkmm.h>
#include <iostream>
#include "sgi_app.h"

int main(int argc, char *argv[])
{
  auto application = SgiApp::create();
  const int status = application->run(argc, argv);
  return status;
}
