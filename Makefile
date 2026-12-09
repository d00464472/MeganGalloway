CXX = g++
CXXFLAGS = -std=c++20 -Wall -Wextra -Werror -pedantic

all: RobotWarz

RobotBase.o: RobotBase.cpp RobotBase.h RadarObj.h
	$(CXX) $(CXXFLAGS) -fPIC -c RobotBase.cpp

Arena.o: Arena.cpp Arena.h RobotBase.h RadarObj.h
	$(CXX) $(CXXFLAGS) -c Arena.cpp

RobotWarz: main.cpp Arena.o RobotBase.o
	$(CXX) $(CXXFLAGS) main.cpp Arena.o RobotBase.o -ldl -o RobotWarz

clean:
	rm -f *.o *.so RobotWarz test_robot

.PHONY: all clean

