// =====================================================================
//  test/platform_check/shim/WebServer.h - signature-only shim
// =====================================================================
#pragma once

#include "Arduino.h"
#include <functional>

#include "WiFiClient.h"

typedef enum { HTTP_ANY, HTTP_GET, HTTP_POST, HTTP_PUT, HTTP_DELETE } HTTPMethod;

class WebServer;

class HTTPClient;  // forward only

class WebServerClient {
 public:
  IPAddress remoteIP();
};

class WebServer {
 public:
  WebServer(int port = 80);
  void begin();
  void stop();
  void handleClient();
  // The real WebServer uses std::function (THandlerFunction), so
  // lambdas are valid handlers.
  typedef std::function<void(void)> THandlerFunction;
  void on(const char *uri, HTTPMethod method, THandlerFunction fn);
  void on(const String &uri, HTTPMethod method, THandlerFunction fn);
  void onNotFound(THandlerFunction fn);
  void send(int code, const char *contentType, const String &content);
  void send(int code, const char *contentType, const char *content);
  void sendHeader(const String &name, const String &value, bool first = false);
  String arg(const String &name);
  String arg(const char *name);
  bool hasArg(const char *name);
  WebServerClient &client();
};
