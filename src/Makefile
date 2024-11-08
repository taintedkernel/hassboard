# compiler flags
MAGICK_CFLAGS?=$(shell GraphicsMagick++-config --cppflags --cxxflags)
LIBPNG_CFLAGS?=$(shell libpng-config --cflags)
WX_CFLAGS?=$(shell wx-config --cxxflags)
CXXFLAGS=-O3 -std=c++20 -W -Wall -Wextra -Wno-unused-parameter -g -D_FILE_OFFSET_BITS=64 $(WX_CFLAGS)

# linker flags
MAGICK_LDFLAGS?=$(shell GraphicsMagick++-config --ldflags --libs)
LIBPNG_LDFLAGS?=$(shell libpng-config --ldflags --libs)
WX_LDFLAGS?=$(shell wx-config --libs)
# LDFLAGS=-L$(HOME)/rpi-rgb-led-matrix/lib -lpthread -lrt -lm -lmosquitto -lrgbmatrix -lpthread $(LIBPNG_LDFLAGS) $(MAGICK_LDFLAGS)
LDFLAGS=-lpthread -lrt -lm -lmosquitto -lpthread $(LIBPNG_LDFLAGS) $(MAGICK_LDFLAGS) $(WX_LDFLAGS)

# includes flags
INCDIR=-I../rpi-rgb-led-matrix/include -I./include
# INCDIR=-I./include

# sources
OBJECTS=smartgirder.o widget.o display.o dashboard.o mqtt.o logger.o secrets.o datetime.o dynamicwidget.o widgetmanager.o font.o weather.o bdf-font.o matrix.o
HEADERS=widget.h display.h dashboard.h mqtt.h logger.h secrets.h datetime.h dynamicwidget.h widgetmanager.h font.h weatherwidget.h weather.h icons.h animatedwidget.h matrix.h

# output
BINARIES=smartgirder

# targets
all : smartgirder ../smartgirder

clean:
	rm *.o smartgirder

../smartgirder: smartgirder
	-pkill $(BINARIES)
	-rm ../$(BINARIES) 2>/dev/null
	cp $(BINARIES) ../$(BINARIES)

nokill: smartgirder

smartgirder: smartgirder.o $(OBJECTS)
	$(CXX) $(CXXFLAGS) $(OBJECTS) -o $(BINARIES) $(LDFLAGS)
	objdump -Sdr $(BINARIES) > $(BINARIES).txt
	nm -lnC $(BINARIES) > $(BINARIES).sym

smartgirder.o : smartgirder.cpp include/dashboard.h include/logger.h include/display.h include/mqtt.h include/widget.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

dashboard.o : dashboard.cpp dynamicwidget.cpp weather.cpp include/dashboard.h include/logger.h include/widget.h include/icons.h include/mqtt.h include/weatherwidget.h include/weather.h include/dynamicwidget.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

widgetmanager.o : widgetmanager.cpp include/widgetmanager.h include/widget.h include/dashboard.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

widget.o : widget.cpp include/display.h include/logger.h include/widget.h include/icons.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

dynamicwidget.o: dynamicwidget.cpp include/dynamicwidget.h include/datetime.h include/logger.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

weather.o: weather.cpp include/weather.h include/icons.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

display.o : display.cpp include/display.h include/logger.h include/widget.h include/datetime.h include/font.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

matrix.o : matrix.cpp include/matrix.h include/display.h ../rpi-rgb-led-matrix/include/graphics.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

mqtt.o : mqtt.cpp include/mqtt.h include/logger.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

datetime.o : datetime.cpp include/datetime.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

logger.o : logger.cpp include/logger.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

secrets.o : secrets.cpp
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

font.o : font.cpp include/font.h include/logger.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<

bdf-font.o : bdf-font.cpp ../rpi-rgb-led-matrix/include/graphics.h
	$(CXX) $(INCDIR) $(CXXFLAGS) -c -o $@ $<