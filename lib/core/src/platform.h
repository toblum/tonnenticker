#pragma once

#include <cstdint>
#include <ctime>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tonnenticker {

// Landscape, origin at the top left.
constexpr int kScreenWidth = 320;
constexpr int kScreenHeight = 240;

struct Point {
    int x;
    int y;
};

// What the touch chip says about the finger.
struct Touch {
    enum class Finger {
        kNone,
        kThere,
        kUnknown,  // it could not be asked right now
    };
    Finger finger = Finger::kNone;
    Point point = {};  // only if it is there
};

struct Area {
    int x;
    int y;
    int width;
    int height;
};

struct Color {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
};

struct HttpRequest {
    std::string url;   // https:// only
    std::string json;  // sent as POST, or GET if empty
    std::string authorization = {};  // value of that header, left out if empty
    int timeout_ms = 15000;          // for each step, for example connecting
};

struct HttpResult {
    int status;  // 0 if no complete response arrived
    // Headers of the same name, empty if missing
    std::string retry_after = {};
    std::string x_ratelimit_reset = {};
};

struct WifiNetwork {
    std::string ssid;  // up to 32 bytes, not necessarily UTF-8, empty if hidden
    int signal;        // dBm, about -30 (next to the router) to -90
    bool secured;      // needs a password
};

enum class WifiResult {
    kConnected,
    kWrongPassword,  // probably, the router does not say so
    kNotFound,
    kFailed,  // found, but the network did not let the device in or gave it no address
    kNotStored,  // works, but would be forgotten with the next restart
};

// A request to the web server of the device, complete and checked for its form only: everything in it
// may be made up. Missing headers are empty.
struct WebRequest {
    std::string method;  // "GET" or "POST"
    std::string target;  // path and query, starts with "/"
    std::string host = {};
    std::string origin = {};
    std::string content_type = {};
    std::string body = {};
    std::string authorization = {};
    uint32_t peer = 0;  // the IPv4 address of the client
    // Of a file ("application/octet-stream"), which is still to come: too large for the memory.
    std::optional<size_t> file_size = {};
};

// Where browsers in the network at home find the device.
struct HomeAddress {
    std::string name;  // "tonnenticker.local" or with a number, empty while it is not known yet
    std::string ip;

    bool operator==(const HomeAddress& other) const { return name == other.name && ip == other.ip; }
};

struct WebResponse;

// Takes a file from a browser piece by piece.
class WebReceiver {
public:
    virtual ~WebReceiver() = default;
    // Whether it can take something right now. The client waits as long as it cannot.
    virtual bool ready() = 0;
    // False if it wants no more. The rest is thrown away then.
    virtual bool write(std::string_view piece) = 0;
    // The whole file has arrived, or as much as it wanted. This is the answer to the request.
    virtual WebResponse finish() = 0;
    // Instead of finish(): the client has gone or takes too long.
    virtual void cancel() = 0;
};

struct WebResponse {
    int status = 200;
    std::string_view headers = {};  // constant, each line with "\r\n" at the end
    std::string body = {};
    std::string_view file = {};  // constant, sent instead of the body
    // Only for a request with `file_size`, and then instead of all the rest: gets the file. Has to
    // live as long as the web server.
    WebReceiver* receiver = nullptr;
    // Instead of all the rest: no answer yet. The web server asks again with the same request.
    bool later = false;
};

// The firmware that is running right now.
struct Firmware {
    enum class State {
        kProven,
        kOnTrial,   // new; without confirm_firmware() the next restart leads back to the one before
        kReturned,  // the one before a newer one that has not proven itself
    };
    std::string version;  // "1.2.3" or "unreleased"
    State state;
};

enum class FirmwareResult {
    kInstalled,  // starts next
    kDamaged,
    kNotStored,  // the flash does not work
};

using WebHandler = std::function<WebResponse(const WebRequest&)>;

// Where the device is found in its hotspot. Some Android phones only offer to open the page of a
// hotspot if its address is not a private one. While it is on, the few devices on the internet
// with an address like this are out of reach, which does not matter. Nor may a phone that has left
// the hotspot send anything personal to this address, see recognise() in web/common.js.
constexpr char kHotspotAddress[] = "4.3.2.1";

// Everything the app core needs from the outside world. One implementation runs
// on the board, one on the PC. The core calls it only from within App::update()
// and the constructor of App, and no call may block noticeably.
class Platform {
public:
    virtual ~Platform() = default;

    // Milliseconds since an arbitrary start. Never jumps, wraps after 49 days.
    virtual uint32_t uptime_ms() = 0;

    // Current time in UTC, or nothing while the clock has not been set.
    virtual std::optional<std::time_t> utc_time() = 0;

    // Passes a stored value on in one or more pieces, or returns false if there is none.
    // So far: "language" ("de" or "en"), "response", the latest dates as a response of binable,
    // "done", the collections that are done, "settings", see settings.h, "today", the latest known day,
    // "fetch", when to fetch next, "hotspot", the password of the hotspot, and the values in location.h.
    using Receiver = std::function<void(std::string_view piece)>;
    virtual bool load(const char* key, const Receiver& receiver) = 0;

    // Stores a value so that it survives a restart. Keys have at most 15 characters. False if that
    // failed; then the earlier value is still there.
    virtual bool save(const char* key, std::string_view value) = 0;

    // Erases everything ever stored, the WiFi credentials included, so that nothing can be read out
    // of the memory either. Then the device starts again like a new one. Once begun, it is carried
    // through even if the power fails in between. False if it could not begin.
    virtual bool factory_reset() = 0;

    // A random number that differs between devices and with each call. Good enough for passwords.
    virtual uint32_t random() = 0;

    // True while there is a network connection.
    virtual bool online() = 0;

    // Looks for networks in the background. The result comes once, in any order.
    virtual void start_wifi_scan() = 0;
    virtual std::optional<std::vector<WifiNetwork>> poll_wifi_scan() = 0;

    // Tries to connect in the background, at most about half a minute. The password is empty for
    // an open network. The result comes once. Only a network that works replaces the stored one;
    // after a failure the platform returns to that.
    virtual void start_wifi(const std::string& ssid, const std::string& password) = 0;
    virtual std::optional<WifiResult> poll_wifi() = 0;

    // The stored network, which the platform stays connected to by itself. Empty if there is
    // none. There is no way to read its password.
    virtual std::string wifi_ssid() = 0;

    // Opens a WPA2 network in which every name leads to kHotspotAddress, so that phones show the page
    // of the device. The other network remains. Both may be called again. False if that failed.
    virtual bool start_hotspot(const std::string& ssid, const std::string& password) = 0;
    virtual void stop_hotspot() = 0;

    // Lets `handler` answer what has arrived at the web server since the last call. While the hotspot
    // is on, only devices in it can reach the server, otherwise only those in the network at home.
    // False while web or name server do not run; just after the start that may take a moment.
    virtual bool serve_web(const WebHandler& handler) = 0;
    // Whether an answer that takes much memory is on its way. That ends after some seconds, however
    // slow the client is.
    virtual bool sends_much() = 0;

    // Nothing without a connection or while the hotspot is on. The name works while serve_web() is being called.
    virtual std::optional<HomeAddress> home_address() = 0;

    // Starts a request in the background. False if one is still running.
    virtual bool start_http(const HttpRequest& request) = 0;

    // Passes on what has arrived since the last call. Returns the result once, after the last
    // piece, and nothing before and afterwards. Pieces of a failed request must be discarded.
    virtual std::optional<HttpResult> poll_http(const Receiver& receiver) = 0;

    // Whether and where the screen is being touched right now.
    virtual Touch touch() = 0;

    // Shows native-endian RGB565 pixels, row by row without padding.
    // The pixels are only valid during the call.
    virtual void draw(const Area& area, const uint16_t* pixels) = 0;

    // Turns the picture by 180 degrees, and with it where touches are. Affects what is drawn from now on.
    virtual void set_rotated(bool rotated) = 0;

    // Light output of each colour, 0 is off. Called only when something changes.
    virtual void set_led(Color color) = 0;

    // The light behind the display, from 0, which is off, to 255. Called only when it changes.
    virtual void set_backlight(int level) = 0;

    // What the light sensor sees, from 0 to 4095. A smaller number means more light: in the dark it is
    // several thousand, in daylight exactly 0.
    virtual int light() = 0;

    virtual Firmware firmware() = 0;
    virtual void confirm_firmware() = 0;

    // Writes a new firmware into the slot that is not running, at most of this size. Until
    // finish_firmware() has returned kInstalled, the running one stays in charge, whatever happens. That
    // checks the whole image as it is in the flash with the hash inside, and that nothing follows it.
    // It may block for some seconds.
    virtual size_t firmware_limit() = 0;
    virtual bool start_firmware(size_t size) = 0;
    virtual bool write_firmware(std::string_view piece) = 0;
    virtual FirmwareResult finish_firmware() = 0;
    virtual void cancel_firmware() = 0;  // also if nothing has been started

    virtual void restart() = 0;

    // The serial line over USB: what has arrived since the last call, and what to send. Both can
    // carry anything, not only text. Others write their logs there, too.
    virtual std::string read_usb() = 0;
    virtual void write_usb(std::string_view data) = 0;
};

// The stored value in one piece, for short ones. Empty if there is none.
inline std::string load_text(Platform& platform, const char* key) {
    std::string text;
    platform.load(key, [&](std::string_view piece) { text += piece; });
    return text;
}

}  // namespace tonnenticker
