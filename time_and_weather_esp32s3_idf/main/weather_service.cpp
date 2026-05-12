#include "weather_service.h"

#include "uart_protocol.h"

namespace app {

namespace {

bool extractQuotedValue(const String& text, const String& key, String& value) {
  const String quotedKey = "\"" + key + "\"";
  const int keyPos = text.indexOf(quotedKey);
  if (keyPos < 0) return false;

  const int colonPos = text.indexOf(':', keyPos + quotedKey.length());
  if (colonPos < 0) return false;

  const int openQuote = text.indexOf('"', colonPos + 1);
  if (openQuote < 0) return false;

  const int closeQuote = text.indexOf('"', openQuote + 1);
  if (closeQuote < 0) return false;

  value = text.substring(openQuote + 1, closeQuote);
  return true;
}

bool extractObjectBodyAfterKey(const String& text, const String& key, String& objectBody) {
  const String quotedKey = "\"" + key + "\"";
  const int keyPos = text.indexOf(quotedKey);
  if (keyPos < 0) return false;

  const int colonPos = text.indexOf(':', keyPos + quotedKey.length());
  if (colonPos < 0) return false;

  const int openBrace = text.indexOf('{', colonPos + 1);
  if (openBrace < 0) return false;

  int depth = 0;
  for (int i = openBrace; i < static_cast<int>(text.length()); ++i) {
    const char ch = text[i];
    if (ch == '{') {
      ++depth;
    } else if (ch == '}') {
      --depth;
      if (depth == 0) {
        objectBody = text.substring(openBrace + 1, i);
        return true;
      }
    }
  }

  return false;
}

bool extractTimestampParts(const String& timestamp, String& date, String& time) {
  const int tPos = timestamp.indexOf('T');
  if (tPos < 0) return false;

  date = timestamp.substring(0, tPos);
  String remainder = timestamp.substring(tPos + 1);
  const int zonePos = remainder.indexOf('+');
  const int minusPos = remainder.indexOf('-');
  int endPos = remainder.length();
  if (zonePos >= 0) {
    endPos = zonePos;
  } else if (minusPos > 0) {
    endPos = minusPos;
  }

  time = remainder.substring(0, endPos);
  return !date.isEmpty() && !time.isEmpty();
}

}  // namespace

bool parseWeatherPayload(const String& nowPayload, const String& suggestionPayload, WeatherState& out) {
  WeatherState parsed;

  String nowObject;
  if (!extractObjectBodyAfterKey(nowPayload, "now", nowObject)) return false;
  if (!extractQuotedValue(nowObject, "temperature", parsed.temp)) return false;
  if (!extractQuotedValue(nowObject, "text", parsed.text)) return false;

  String lastUpdate;
  if (!extractQuotedValue(nowPayload, "last_update", lastUpdate)) return false;
  if (!extractTimestampParts(lastUpdate, parsed.date, parsed.time)) return false;

  String suggestionObject;
  if (extractObjectBodyAfterKey(suggestionPayload, "suggestion", suggestionObject)) {
    String dressingObject;
    if (extractObjectBodyAfterKey(suggestionObject, "dressing", dressingObject)) {
      extractQuotedValue(dressingObject, "brief", parsed.dressing);
    }

    String uvObject;
    if (extractObjectBodyAfterKey(suggestionObject, "uv", uvObject)) {
      extractQuotedValue(uvObject, "brief", parsed.uv);
    }

    String fluObject;
    if (extractObjectBodyAfterKey(suggestionObject, "flu", fluObject)) {
      extractQuotedValue(fluObject, "brief", parsed.flu);
    }
  }

  parsed.valid = true;
  parsed.stale = false;
  out = parsed;
  return true;
}

bool WeatherService::httpGet(const String& url, String& payload) {
  if (WiFi.status() != WL_CONNECTED) return false;

  WiFiClient client;
  HTTPClient http;
  if (!http.begin(client, url)) return false;
  http.setTimeout(15000);

  const int httpCode = http.GET();
  if (httpCode <= 0) {
    http.end();
    return false;
  }

  payload = http.getString();
  http.end();
  return httpCode >= 200 && httpCode < 300;
}

bool WeatherService::fetch(const String& city, WeatherState& out) {
  if (apiKey_.isEmpty() || city.isEmpty()) return false;

  const String encodedCity = urlEncodeValue(city);
  const String nowUrl =
      "http://api.seniverse.com/v3/weather/now.json?key=" + apiKey_ + "&location=" + encodedCity +
      "&language=en&unit=c";
  const String suggestionUrl =
      "http://api.seniverse.com/v3/life/suggestion.json?key=" + apiKey_ + "&location=" + encodedCity +
      "&language=en";

  String nowPayload;
  String suggestionPayload;
  if (!httpGet(nowUrl, nowPayload)) return false;
  if (!httpGet(suggestionUrl, suggestionPayload)) {
    suggestionPayload = "";
  }
  return parseWeatherPayload(nowPayload, suggestionPayload, out);
}

}  // namespace app
