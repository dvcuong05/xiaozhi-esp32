#pragma once

#include <esp_http_server.h>
#include "kynangso_web_gzip.h"

namespace kynangso::web_ui {
template <size_t N>
esp_err_t SendPacked(httpd_req_t* req, const unsigned char (&payload)[N]) {
    esp_err_t result = httpd_resp_set_hdr(req, "Content-Encoding", "gzip");
    if (result != ESP_OK)
        return result;
    return httpd_resp_send(req, reinterpret_cast<const char*>(payload), N);
}
}  // namespace kynangso::web_ui
