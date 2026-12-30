#ifndef MOCK_HTTP_CLIENT_H
#define MOCK_HTTP_CLIENT_H

#include <Arduino.h>
#include <map>
#include <string>
#include <vector>

#define HTTP_CODE_OK 200

struct MockResponse {
    int code = HTTP_CODE_OK;
    std::string body;
    int size = -1; // Content-Length
    bool stalls = false; // Keep the connection open after the body was sent
};

// Define the responses here, unknown URLs result in a connection error
struct MockServer {
    std::map<std::string, MockResponse> responses;
    std::vector<std::string> requests;
};

inline MockServer &mockServer() {
    static MockServer server;
    return server;
}

class WiFiClient {
public:
    int available() { return m_response.body.size() - m_pos; }
    bool connected() { return m_response.stalls || available() > 0; }
    int read(uint8_t *buffer, size_t size) {
        // Data arrives in small packets
        size = min(size, min((size_t) available(), (size_t) 7));
        m_response.body.copy(reinterpret_cast<char *>(buffer), size, m_pos);
        m_pos += size;
        return size;
    }

private:
    friend class HTTPClient;
    MockResponse m_response;
    size_t m_pos = 0;
};

class HTTPClient {
public:
    void useHTTP10(bool) {}
    bool begin(const char *url) {
        m_url = url;
        return true;
    }
    int GET() {
        mockServer().requests.push_back(m_url);
        auto response = mockServer().responses.find(m_url);
        if (response == mockServer().responses.end()) {
            return -1;
        }
        m_client.m_response = response->second;
        return response->second.code;
    }
    String errorToString(int) { return "error"; }
    int getSize() { return m_client.m_response.size; }
    WiFiClient *getStreamPtr() { return &m_client; }
    void end() {}

private:
    std::string m_url;
    WiFiClient m_client;
};

#endif // MOCK_HTTP_CLIENT_H
