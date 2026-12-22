/*
  Pull firmware updates from GitHub Releases.

  Replaces ESP32-OTA-Pull (v1.0.0 to v1.0.2), which cannot download from GitHub Releases: its HTTPClient does not
  follow redirects, and every release download URL answers with a 302 to release-assets.githubusercontent.com.
  It also compared versions as strings ("1.10" < "1.9").

  Manifest format (same keys as ESP32-OTA-Pull, plus optional SHA256 and Size):
    {"Configurations": [
      {"Board": "bluesmirf-v2", "Version": "2.0",
       "URL": "https://github.com/<owner>/<repo>/releases/download/v2.0/esp32bt-bridge_bluesmirf-v2_v2.0.bin",
       "SHA256": "<64 hex>", "Size": 1234567}, ...]}

  The first entry whose Board matches the update id (or has no Board), and whose Stack matches the BLE stacks of the
  running image (or has no Stack), is used. NimBLE-only images use the update id "<board>-nimble", so an update
  never swaps the BLE stack an image was built with. When SHA256 is present, the image is hashed while it is written
  and only marked bootable if the hash matches.

  TLS: every connection (github.com and the release-asset host it redirects to) must chain to one of the root CAs
  pinned in certs/github-roots.pem (compiled in as GithubRoots.h). If the check fails nothing is installed. Units in
  the field only get new pins by updating; if GitHub changes certificate authority before a unit updates, that unit
  needs one USB flash. The weekly workflow .github/workflows/check-github-certs.yml watches for such changes.
  The SHA-256 check in the manifest stays on top of TLS.
*/

#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Update.h>
#include <WiFiClientSecure.h>
#include <mbedtls/sha256.h>

#include "../BridgeCore/Version.h"
#include "GithubRoots.h" // GITHUB_ROOTS_PEM, generated from certs/github-roots.pem

// Roots the updater trusts. -DOTA_TLS_SELFTEST builds trust only roots no GitHub host uses, so every update must
// fail with OTA_TLS_FAILED (hardware test of the failure path, docs/TESTING.md step 10).
#ifdef OTA_TLS_SELFTEST
#define OTA_ROOT_CAS GITHUB_ROOTS_UNUSED_PEM
#else
#define OTA_ROOT_CAS GITHUB_ROOTS_PEM
#endif

namespace ota
{

enum Result
{
    OTA_OK = 0,
    OTA_HTTP_FAILED,
    OTA_JSON_ERROR,
    OTA_NO_BOARD_ENTRY,
    OTA_BEGIN_FAILED,
    OTA_WRITE_ERROR,
    OTA_SIZE_MISMATCH,
    OTA_HASH_MISMATCH,
    OTA_BAD_MANIFEST,
    OTA_TLS_FAILED, // Certificate not accepted: does not chain to a pinned root, or wrong host name
    OTA_TLS_ERROR,  // Other mbedTLS failure (connection closed during the handshake, out of memory, TLS alert)
};

inline const char *resultText(Result result)
{
    switch (result)
    {
    case OTA_OK:
        return "OK";
    case OTA_HTTP_FAILED:
        return "HTTP request failed";
    case OTA_JSON_ERROR:
        return "Manifest is not valid JSON";
    case OTA_NO_BOARD_ENTRY:
        return "Manifest has no firmware for this board";
    case OTA_BEGIN_FAILED:
        return "Not enough space for the update";
    case OTA_WRITE_ERROR:
        return "Flash write failed or download was cut short";
    case OTA_SIZE_MISMATCH:
        return "Downloaded size does not match the manifest";
    case OTA_HASH_MISMATCH:
        return "SHA-256 does not match the manifest, update discarded";
    case OTA_BAD_MANIFEST:
        return "Manifest entry has a malformed SHA256 value";
    case OTA_TLS_FAILED:
        return "TLS certificate check failed: the server's certificate does not chain to a pinned GitHub root CA "
               "(or does not match the host name). Nothing was installed. Update over USB (docs/TESTING.md) or wait "
               "for a release with new certificates";
    case OTA_TLS_ERROR:
        return "TLS connection failed (network or memory error, not a certificate problem). Nothing was installed. "
               "Try again";
    }
    return "Unknown";
}

struct Release
{
    String version;
    String url;
    String sha256; // Lower-case hex, empty if the manifest has none
    int32_t size = -1;
};

typedef void (*ProgressCallback)(int bytesWritten, int totalLength);

inline void prepareHttp(HTTPClient &http)
{
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS); // GitHub release URLs redirect (302)
    http.setRedirectLimit(5);
    // GitHub redirects from github.com to release-assets.githubusercontent.com. With reuse on, core 3.0.7's
    // HTTPClient keeps the github.com TLS socket open and sends the next request over it.
    http.setReuse(false);
    http.setTimeout(15000);
    http.setUserAgent("esp32bt-bridge");
}

// Result for a request that did not return 200: OTA_TLS_FAILED if the server's certificate was not accepted (mbedTLS
// MBEDTLS_ERR_X509_CERT_VERIFY_FAILED, -0x2700), OTA_TLS_ERROR for any other mbedTLS error (-0x1000 and below), else
// OTA_HTTP_FAILED. lastError() holds the socket number after a good connect and -1 for a plain socket/DNS failure or
// a handshake timeout (core 3.0.7 ssl_client.cpp), which therefore report as HTTP failures.
inline Result failureFor(WiFiClientSecure &client)
{
    char text[96];
    int error = client.lastError(text, sizeof(text));
    if (error > -0x1000)
        return OTA_HTTP_FAILED;
    log_e("TLS error -0x%04X: %s", -error, text);
    return (error == -0x2700) ? OTA_TLS_FAILED : OTA_TLS_ERROR;
}

// Download the manifest and pick the entry for boardId (update id) and imageStack ("Bluedroid", "NimBLE",
// "Bluedroid+NimBLE")
inline Result fetchManifest(const char *manifestUrl, const char *boardId, const char *imageStack, Release &release,
                            int &httpCode)
{
    WiFiClientSecure client;
    client.setCACert(OTA_ROOT_CAS); // All pinned roots; the same client serves every redirect hop
    HTTPClient http;
    prepareHttp(http);
    if (!http.begin(client, manifestUrl))
    {
        httpCode = -1;
        return OTA_HTTP_FAILED;
    }
    httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK)
    {
        http.end();
        return failureFor(client);
    }
    String payload = http.getString();
    http.end();

    JsonDocument doc;
    if (deserializeJson(doc, payload) != DeserializationError::Ok)
        return OTA_JSON_ERROR;

    for (JsonObject config : doc["Configurations"].as<JsonArray>())
    {
        const char *board = config["Board"] | "";
        if ((strlen(board) > 0) && (strcmp(board, boardId) != 0))
            continue;
        const char *stack = config["Stack"] | "";
        if ((strlen(stack) > 0) && (strcmp(stack, imageStack) != 0))
            continue; // Built with other BLE stacks: never install it over this image
        const char *url = config["URL"] | "";
        if (strlen(url) == 0)
            continue;
        release.version = (const char *)(config["Version"] | "");
        release.url = url;
        release.sha256 = (const char *)(config["SHA256"] | "");
        release.sha256.toLowerCase();
        if ((release.sha256.length() > 0) && !bridge::isSha256Hex(release.sha256.c_str()))
            return OTA_BAD_MANIFEST; // Present but unusable: refuse rather than skip the check
        release.size = config["Size"] | -1;
        return OTA_OK;
    }
    return OTA_NO_BOARD_ENTRY;
}

// Download release.url into the inactive OTA partition. On success the new image boots after ESP.restart().
inline Result install(const Release &release, ProgressCallback progress, int &httpCode)
{
    WiFiClientSecure client;
    client.setCACert(OTA_ROOT_CAS); // All pinned roots; the same client serves every redirect hop
    HTTPClient http;
    prepareHttp(http);
    if (!http.begin(client, release.url))
    {
        httpCode = -1;
        return OTA_HTTP_FAILED;
    }
    httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK)
    {
        http.end();
        return failureFor(client);
    }

    int totalLength = http.getSize(); // -1 if the server did not send Content-Length
    if ((release.size > 0) && (totalLength > 0) && (totalLength != release.size))
    {
        http.end();
        return OTA_SIZE_MISMATCH;
    }

    if (!Update.begin((totalLength > 0) ? (size_t)totalLength : UPDATE_SIZE_UNKNOWN))
    {
        http.end();
        return OTA_BEGIN_FAILED;
    }

    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    mbedtls_sha256_starts(&sha, 0); // 0 = SHA-256

    NetworkClient *stream = http.getStreamPtr();
    static uint8_t buffer[2048];
    int written = 0;
    uint32_t lastData = millis();
    Result result = OTA_OK;

    while ((totalLength < 0) || (written < totalLength))
    {
        size_t available = stream->available();
        if (available == 0)
        {
            if (!http.connected() || ((millis() - lastData) > 15000))
                break; // Done (unknown length) or stalled
            delay(1);
            continue;
        }
        size_t toRead = (available < sizeof(buffer)) ? available : sizeof(buffer);
        size_t got = stream->readBytes(buffer, toRead);
        if (got == 0)
            continue;
        lastData = millis();
        mbedtls_sha256_update(&sha, buffer, got);
        if (Update.write(buffer, got) != got)
        {
            result = OTA_WRITE_ERROR;
            break;
        }
        written += got;
        if (progress != nullptr)
            progress(written, (totalLength > 0) ? totalLength : written);
    }
    http.end();

    uint8_t digest[32];
    mbedtls_sha256_finish(&sha, digest);
    mbedtls_sha256_free(&sha);

    if ((result == OTA_OK) && (totalLength > 0) && (written != totalLength))
        result = OTA_WRITE_ERROR;
    if ((result == OTA_OK) && (release.size > 0) && (written != release.size))
        result = OTA_SIZE_MISMATCH;
    if ((result == OTA_OK) && (release.sha256.length() == 64))
    {
        char hex[65];
        for (int x = 0; x < 32; x++)
            snprintf(&hex[x * 2], 3, "%02x", digest[x]);
        if (release.sha256 != String(hex))
            result = OTA_HASH_MISMATCH;
    }

    if (result != OTA_OK)
    {
        Update.abort();
        return result;
    }
    if (!Update.end(true))
        return OTA_WRITE_ERROR;
    return OTA_OK;
}

} // namespace ota
