#pragma once
#include "httplib.h"

class WebServer {
private:
    httplib::Server svr;
    int port = 8080;
public:
    void Start();
};
