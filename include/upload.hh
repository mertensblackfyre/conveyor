#pragma once

#include "common.hh"
#include "log.hh"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <curl/curl.h>
#include <filesystem>
#include <fmt/base.h>
#include <fmt/format.h>
#include <logger.hpp>
#include <memory>
#include <nlohmann/json.hpp>
#include <string>
#include <string_view>
#include <utility>

class Upload {
public:
  struct Credentials {
    std::string access_token;
    std::string client_id;
    std::string client_secret;
    std::string refresh_token;
    std::string folder_id;
  };

private:
  Credentials creds_{};

  static inline void ensure_curl_init();
  static inline size_t write_cb(char *ptr, size_t size, size_t nmemb,
                                void *userdata);
  static inline size_t header_cb(char *buffer, size_t size, size_t nitems,
                                 void *userdata);
  static inline size_t read_cb(char *buffer, size_t size, size_t nitems,
                               void *userdata);

  inline void load_env_defaults();
  inline bool ensure_access_token();
  inline bool refresh_access_token();
  inline bool create_upload_session(const std::string &remote_name,
                                    std::string &upload_url, long &http_code);
  inline bool send_file_data(const std::string &file_path,
                             const std::string &upload_url, long &http_code);

public:
  Upload() { load_env_defaults(); }
  explicit Upload(Credentials creds) : creds_(std::move(creds)) {
    load_env_defaults();
  }

  inline bool upload_file(const std::string &file_path,
                          const std::string &remote_name = "");
  inline bool upload(const std::string &path);
};

inline void Upload::ensure_curl_init() {
  struct CurlGlobal {
    CurlGlobal() { curl_global_init(CURL_GLOBAL_DEFAULT); }
    ~CurlGlobal() { curl_global_cleanup(); }
  };
  static const CurlGlobal guard;
}

inline size_t Upload::write_cb(char *ptr, size_t size, size_t nmemb,
                               void *userdata) {
  const size_t total = size * nmemb;
  auto *out = static_cast<std::string *>(userdata);
  out->append(ptr, total);
  return total;
}

inline size_t Upload::header_cb(char *buffer, size_t size, size_t nitems,
                                void *userdata) {
  const size_t total = size * nitems;
  auto *location = static_cast<std::string *>(userdata);
  std::string_view line(buffer, total);

  constexpr std::string_view prefix = "location:";
  if (line.size() >= prefix.size()) {
    bool match = std::equal(
        prefix.begin(), prefix.end(), line.begin(), [](char a, char b) {
          return a ==
                 static_cast<char>(std::tolower(static_cast<unsigned char>(b)));
        });
    if (match) {
      line.remove_prefix(prefix.size());
      while (!line.empty() && (line.front() == ' ' || line.front() == '\t')) {
        line.remove_prefix(1);
      }
      while (!line.empty() && (line.back() == '\r' || line.back() == '\n' ||
                               line.back() == ' ')) {
        line.remove_suffix(1);
      }
      *location = std::string(line);
    }
  }
  return total;
}

inline size_t Upload::read_cb(char *buffer, size_t size, size_t nitems,
                              void *userdata) {
  auto *fp = static_cast<std::FILE *>(userdata);
  return std::fread(buffer, size, nitems, fp);
}

inline void Upload::load_env_defaults() {
  auto env_or = [](const char *name, std::string &target) {
    if (target.empty()) {
      if (const char *val = std::getenv(name)) {
        target = val;
      }
    }
  };
  env_or("GDRIVE_ACCESS_TOKEN", creds_.access_token);
  env_or("GDRIVE_CLIENT_ID", creds_.client_id);
  env_or("GDRIVE_CLIENT_SECRET", creds_.client_secret);
  env_or("GDRIVE_REFRESH_TOKEN", creds_.refresh_token);
  env_or("GDRIVE_FOLDER_ID", creds_.folder_id);
}

inline bool Upload::ensure_access_token() {
  if (!creds_.access_token.empty()) {
    return true;
  }
  return refresh_access_token();
}

inline bool Upload::refresh_access_token() {
  if (creds_.client_id.empty() || creds_.client_secret.empty() ||
      creds_.refresh_token.empty()) {
    console_log(logalter::LogLevel::ERROR,
                "missing Google Drive OAuth credentials");
    return false;
  }

  ensure_curl_init();
  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(),
                                                           curl_easy_cleanup);
  if (!curl) {
    console_log(logalter::LogLevel::ERROR, "failed to initialize libcurl");
    return false;
  }

  auto escape = [&](const std::string &s) -> std::string {
    std::unique_ptr<char, decltype(&curl_free)> escaped(
        curl_easy_escape(curl.get(), s.c_str(), static_cast<int>(s.size())),
        curl_free);
    return escaped ? std::string(escaped.get()) : "";
  };

  const std::string body = "client_id=" + escape(creds_.client_id) +
                           "&client_secret=" + escape(creds_.client_secret) +
                           "&refresh_token=" + escape(creds_.refresh_token) +
                           "&grant_type=refresh_token";

  std::string response;
  curl_easy_setopt(curl.get(), CURLOPT_URL,
                   "https://oauth2.googleapis.com/token");
  curl_easy_setopt(curl.get(), CURLOPT_POST, 1L);
  curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDS, body.c_str());
  curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDSIZE,
                   static_cast<long>(body.size()));
  curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &response);

  const CURLcode res = curl_easy_perform(curl.get());
  long http_code = 0;
  curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);

  if (res != CURLE_OK || http_code < 200 || http_code >= 300) {
    console_log(
        logalter::LogLevel::ERROR,
        fmt::format("failed refreshing Google Drive token (http {}): {}",
                    http_code,
                    res == CURLE_OK ? response : curl_easy_strerror(res)));
    return false;
  }

  nlohmann::json j = nlohmann::json::parse(response, nullptr, false);
  if (j.is_discarded() || !j.contains("access_token") ||
      !j["access_token"].is_string()) {
    console_log(logalter::LogLevel::ERROR,
                "invalid OAuth token response from Google");
    return false;
  }

  creds_.access_token = j["access_token"].get<std::string>();
  return true;
}

inline bool Upload::create_upload_session(const std::string &remote_name,
                                          std::string &upload_url,
                                          long &http_code) {
  ensure_curl_init();
  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(),
                                                           curl_easy_cleanup);
  if (!curl) {
    console_log(logalter::LogLevel::ERROR, "failed to initialize libcurl");
    return false;
  }

  nlohmann::json meta = {{"name", remote_name}};
  if (!creds_.folder_id.empty()) {
    meta["parents"] = nlohmann::json::array({creds_.folder_id});
  }
  const std::string meta_str = meta.dump();

  struct curl_slist *raw_headers = nullptr;
  raw_headers = curl_slist_append(
      raw_headers, ("Authorization: Bearer " + creds_.access_token).c_str());
  raw_headers = curl_slist_append(
      raw_headers, "Content-Type: application/json; charset=UTF-8");
  std::unique_ptr<struct curl_slist, decltype(&curl_slist_free_all)> headers(
      raw_headers, curl_slist_free_all);

  std::string response;
  upload_url.clear();
  http_code = 0;

  curl_easy_setopt(
      curl.get(), CURLOPT_URL,
      "https://www.googleapis.com/upload/drive/v3/files?uploadType=resumable");
  curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER, headers.get());
  curl_easy_setopt(curl.get(), CURLOPT_POST, 1L);
  curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDS, meta_str.c_str());
  curl_easy_setopt(curl.get(), CURLOPT_POSTFIELDSIZE,
                   static_cast<long>(meta_str.size()));
  curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &response);
  curl_easy_setopt(curl.get(), CURLOPT_HEADERFUNCTION, header_cb);
  curl_easy_setopt(curl.get(), CURLOPT_HEADERDATA, &upload_url);

  const CURLcode res = curl_easy_perform(curl.get());
  curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);

  if (res != CURLE_OK || http_code < 200 || http_code >= 300 ||
      upload_url.empty()) {
    if (http_code != 401) {
      console_log(
          logalter::LogLevel::ERROR,
          fmt::format("failed starting Drive upload (http {}): {}", http_code,
                      res == CURLE_OK ? response : curl_easy_strerror(res)));
    }
    return false;
  }

  return true;
}

inline bool Upload::send_file_data(const std::string &file_path,
                                   const std::string &upload_url,
                                   long &http_code) {
  std::error_code ec;
  const auto file_size = std::filesystem::file_size(file_path, ec);
  if (ec) {
    console_log(
        logalter::LogLevel::ERROR,
        fmt::format("failed getting size for {}: {}", file_path, ec.message()));
    return false;
  }

  struct FileCloser {
    void operator()(std::FILE *f) const {
      if (f) {
        std::fclose(f);
      }
    }
  };
  std::unique_ptr<std::FILE, FileCloser> fp(
      std::fopen(file_path.c_str(), "rb"));
  if (!fp) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("failed opening {} for upload", file_path));
    return false;
  }

  ensure_curl_init();
  std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> curl(curl_easy_init(),
                                                           curl_easy_cleanup);
  if (!curl) {
    console_log(logalter::LogLevel::ERROR, "failed to initialize libcurl");
    return false;
  }

  struct curl_slist *raw_headers = nullptr;
  raw_headers = curl_slist_append(
      raw_headers, ("Authorization: Bearer " + creds_.access_token).c_str());
  raw_headers =
      curl_slist_append(raw_headers, "Content-Type: application/octet-stream");
  std::unique_ptr<struct curl_slist, decltype(&curl_slist_free_all)> headers(
      raw_headers, curl_slist_free_all);

  std::string response;
  http_code = 0;

  curl_easy_setopt(curl.get(), CURLOPT_URL, upload_url.c_str());
  curl_easy_setopt(curl.get(), CURLOPT_HTTPHEADER, headers.get());
  curl_easy_setopt(curl.get(), CURLOPT_UPLOAD, 1L);
  curl_easy_setopt(curl.get(), CURLOPT_READFUNCTION, read_cb);
  curl_easy_setopt(curl.get(), CURLOPT_READDATA, fp.get());
  curl_easy_setopt(curl.get(), CURLOPT_INFILESIZE_LARGE,
                   static_cast<curl_off_t>(file_size));
  curl_easy_setopt(curl.get(), CURLOPT_WRITEFUNCTION, write_cb);
  curl_easy_setopt(curl.get(), CURLOPT_WRITEDATA, &response);

  const CURLcode res = curl_easy_perform(curl.get());
  curl_easy_getinfo(curl.get(), CURLINFO_RESPONSE_CODE, &http_code);

  if (res != CURLE_OK || (http_code != 200 && http_code != 201)) {
    console_log(
        logalter::LogLevel::ERROR,
        fmt::format("failed uploading {} (http {}): {}",
                    Common::shorten_path_tail(file_path), http_code,
                    res == CURLE_OK ? response : curl_easy_strerror(res)));
    return false;
  }

  console_log(logalter::LogLevel::INFO,
              fmt::format("uploaded {} to Google Drive",
                          Common::shorten_path_tail(file_path)));
  return true;
}

inline bool Upload::upload_file(const std::string &file_path,
                                const std::string &remote_name) {
  std::error_code ec;
  if (!std::filesystem::exists(file_path, ec) ||
      !std::filesystem::is_regular_file(file_path, ec)) {
    console_log(
        logalter::LogLevel::ERROR,
        fmt::format("upload target is not a regular file: {}", file_path));
    return false;
  }

  if (!ensure_access_token()) {
    return false;
  }

  const std::string name =
      remote_name.empty() ? std::filesystem::path(file_path).filename().string()
                          : remote_name;

  std::string upload_url;
  long http_code = 0;
  if (!create_upload_session(name, upload_url, http_code)) {
    if (http_code == 401 && refresh_access_token()) {
      if (!create_upload_session(name, upload_url, http_code)) {
        return false;
      }
    } else {
      return false;
    }
  }

  return send_file_data(file_path, upload_url, http_code);
}

inline bool Upload::upload(const std::string &path) {
  std::error_code ec;
  if (!std::filesystem::exists(path, ec)) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("path does not exist: {}", path));
    return false;
  }

  if (std::filesystem::is_regular_file(path, ec)) {
    return upload_file(path);
  }

  if (!std::filesystem::is_directory(path, ec)) {
    console_log(logalter::LogLevel::ERROR,
                fmt::format("unsupported upload target: {}", path));
    return false;
  }

  bool all_ok = true;
  constexpr std::string_view suffix = ".tar.zst";

  for (const auto &entry : std::filesystem::directory_iterator(path, ec)) {
    if (entry.is_directory()) {
      continue;
    }
    const std::string filename = entry.path().filename().string();
    if (filename.size() <= suffix.size() ||
        std::string_view(filename).substr(filename.size() - suffix.size()) !=
            suffix) {
      continue;
    }
    if (!upload_file(entry.path().string())) {
      all_ok = false;
    }
  }

  return all_ok;
}
