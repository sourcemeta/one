sourcemeta_library(NAMESPACE sourcemeta PROJECT one NAME http
  PRIVATE_HEADERS uwebsockets.h error.h request.h response.h metrics.h
    helpers.h server.h)

target_link_libraries(sourcemeta_one_http INTERFACE sourcemeta::core::error)
target_link_libraries(sourcemeta_one_http INTERFACE sourcemeta::core::json)
target_link_libraries(sourcemeta_one_http INTERFACE sourcemeta::core::time)
target_link_libraries(sourcemeta_one_http INTERFACE sourcemeta::core::http)
target_link_libraries(sourcemeta_one_http INTERFACE sourcemeta::core::numeric)
target_link_libraries(sourcemeta_one_http INTERFACE sourcemeta::core::text)
target_link_libraries(sourcemeta_one_http INTERFACE sourcemeta::core::uri)
target_link_libraries(sourcemeta_one_http INTERFACE sourcemeta::core::gzip)
target_link_libraries(sourcemeta_one_http INTERFACE sourcemeta::one::shared)
target_link_libraries(sourcemeta_one_http INTERFACE uNetworking::uSockets)
target_link_libraries(sourcemeta_one_http INTERFACE uNetworking::uWebSockets)
