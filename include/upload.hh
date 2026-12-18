#pragma once

#include <curl/curl.h>

class Upload {

private:
  // CURL *curl;
  // CURLcode res;

  // curl_global_init(CURL_GLOBAL_DEFAULT);

  // curl = curl_easy_init();

public:
  Upload() = default;
  inline bool test_upload();
};

inline bool Upload::test_upload() { return true; };
