#pragma once
#include "httplib.h"

class WebServer {
public:
    void Start();
private:
    httplib::Server svr;
    int port = 8777;
};