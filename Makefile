CXX ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall
PKGS := gtkmm-4.0
CXXFLAGS += $(shell pkg-config --cflags $(PKGS))
LIBS := $(shell pkg-config --libs $(PKGS))
OBJS := sgi_app.o sgi_app_window.o sgi_draw_area.o sgi_loader.o cli_sgi_gtkmm.o

# TAGS is deliberately not a prerequisite: it needs etags, which is not required
# to build or run the viewer. Build it explicitly with `make TAGS`.
cli_sgi_gtkmm : $(OBJS)
	$(CXX) $(CXXFLAGS) -o $@ $(OBJS) $(LIBS)

sgi_draw_area.o: sgi_draw_area.cc sgi_draw_area.h sgi_loader.h
	$(CXX) $(CXXFLAGS) -c $< -o $@

sgi_loader.o: sgi_loader.cc sgi_loader.h
	$(CXX) $(CXXFLAGS) -c $< -o $@

sgi_app.o: sgi_app.cc sgi_app.h
	$(CXX) $(CXXFLAGS) -c $< -o $@

sgi_app_window.o: sgi_app_window.cc sgi_app_window.h
	$(CXX) $(CXXFLAGS) -c $< -o $@

cli_sgi_gtkmm.o: cli_sgi_gtkmm.cc
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean : 
	rm -f cli_sgi_gtkmm $(OBJS) TAGS

run: cli_sgi_gtkmm
	./cli_sgi_gtkmm "$(DIR)"

TAGS:
	find . -name "*.h" -print | etags -
	find . -name "*.cc" -print | xargs etags -a

.PHONY: clean run TAGS
