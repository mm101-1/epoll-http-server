CXX   	 := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -g -O0 -I. -Iconnection -Ievent_loop -IDbPool
LDFLAGS	 := -lpthread -lmysqlclient
TARGET	 := server

SOURCES	 := main.cpp event_loop/event_loop.cpp http_parser.cpp DbPool/db_pool.cpp
OBJECTS	 :=	$(SOURCES:.cpp=.o)

all:$(TARGET)

$(TARGET): $(OBJECTS)
	$(CXX) $(CXXFLAGS) -o $@ $^ $(LDFLAGS)

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

clean:
	rm -f $(TARGET) $(OBJECTS)

run: $(TARGET)
	./$(TARGET) 8080