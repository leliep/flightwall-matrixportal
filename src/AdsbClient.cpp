#include "RouteCallsign.hpp"
#include "TemporaryPsram.hpp"
#include "AdsbClient.hpp"
#include "NetworkRecovery.hpp"
#include "NetworkIo.hpp"
#include "Geo.hpp"
#include "AdsbPacing.hpp"
#include <ctime>
#include <cmath>

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>

#include <algorithm>
#include <utility>

AdsbResult AdsbClient::fetch(const ProcessingConfig& config) {
  AdsbResult result;
  HTTPClient http;
  WiFiClient plainClient;
  WiFiClientSecure secureClient;
  // ArduinoJson reads HTTPClient's underlying stream directly. HTTP/1.1
  // chunk markers would otherwise be exposed to the JSON parser by services
  // such as adsb.fi/Cloudflare. HTTP/1.0 requests a connection-delimited body
  // without transfer-encoding chunks and keeps parsing memory-efficient.
  http.useHTTP10(true);
  http.setConnectTimeout(4000);
  http.setTimeout(6000);
  const bool secure = url_.startsWith("https://");
  if (secure) {
    // The controller may not have a trusted wall clock before the first ADS-B
    // response. The connection is encrypted, but the certificate cannot be
    // validated reliably at that point.
    secureClient.setInsecure();
  }
  const bool began = secure ? http.begin(secureClient, url_)
                            : http.begin(plainClient, url_);
  if (!began) {
    result.error = "Ungültige ADS-B-Adresse";
    return result;
  }

  http.addHeader("Accept", "application/json");
  http.addHeader("User-Agent",
                 "FlightWall-MatrixPortal/3 (+https://github.com/leliep/flightwall-matrixportal)");

  const char*responseHeaders[]={"Retry-After"};
  http.collectHeaders(responseHeaders,1);
  int status;
  { NetworkIoScope io; status = http.GET(); }
  if (networkOperationCancelled()) { { NetworkIoScope io; http.end(); } return result; }
  result.httpStatus = status;
  if(status==429)result.retryAfterSeconds=AdsbPacing::retryAfter(http.header("Retry-After").c_str(),uint64_t(time(nullptr)));
  result.transportFailed = NetworkRecovery::isTransportFailure(status);
  result.httpResponded = status > 0;
  if (status != HTTP_CODE_OK) {
    result.error = "ADS-B HTTP " + String(status);
    { NetworkIoScope io; http.end(); }
    return result;
  }

  JsonDocument filter(&temporaryJsonAllocator());
  filter["now"] = true;
  const char* fields[] = {"hex",       "flight",    "r",         "t",
                          "desc",      "ownOp",     "category",  "dbFlags",
                          "lat",       "lon",       "alt_baro",  "alt_geom",
                          "gs",        "track",     "baro_rate", "geom_rate",
                          "seen",      "seen_pos",  "squawk",    "ground",
                          "on_ground"};
  for (const char* field : fields) {
    filter["aircraft"][0][field] = true;
    filter["ac"][0][field] = true;
  }

  if (filter.overflowed()) {
    result.error="ADS-B filter: PSRAM allocation failed";
    { NetworkIoScope io; http.end(); }return result;
  }
  JsonDocument document(&temporaryJsonAllocator());
  DeserializationError error;
  {
    NetworkIoScope io;
    error = deserializeJson(document, http.getStream(), DeserializationOption::Filter(filter));
  }
  if (networkOperationCancelled()) { { NetworkIoScope io; http.end(); } return result; }
  if (error) {
    result.error = "ADS-B JSON: " + String(error.c_str());
    { NetworkIoScope io; http.end(); }
    return result;
  }

  const bool hasReadsbAircraft = document["aircraft"].is<JsonArrayConst>();
  const bool hasAdsbFiAircraft = document["ac"].is<JsonArrayConst>();
  if (!hasReadsbAircraft && !hasAdsbFiAircraft) {
    result.error = "ADS-B JSON: Format";
    { NetworkIoScope io; http.end(); }
    return result;
  }

  // readsb exposes `now` as a JSON floating-point Unix timestamp. Reading it
  // with an unsigned default can fail ArduinoJson's type check and yield zero.
  double feedTimestamp = document["now"].isNull()
                             ? 0.0
                             : document["now"].as<double>();
  // readsb uses seconds, while the adsb.fi v3 API uses milliseconds.
  if (feedTimestamp > 100000000000.0) feedTimestamp /= 1000.0;
  result.feedTimestamp = static_cast<uint32_t>(feedTimestamp);
  JsonArrayConst rawAircraft = hasReadsbAircraft
                                   ? document["aircraft"].as<JsonArrayConst>()
                                   : document["ac"].as<JsonArrayConst>();
  result.receivedAircraft = rawAircraft.size();
  result.observedAircraftIdentities.reserve(
      std::min<size_t>(rawAircraft.size(), 128));
  result.candidates.reserve(std::min<size_t>(rawAircraft.size(), 64));
  for (JsonObjectConst raw : rawAircraft) {
    const bool fresh = raw["seen"].isNull() ||
        (std::isfinite(raw["seen"].as<float>()) && raw["seen"].as<float>() >= 0 &&
         raw["seen"].as<float>() <= config.maxPositionAgeSeconds);
    if (fresh) {
      const uint64_t identity = aircraftIdentityFromJson(raw);
      if (identity) result.observedAircraftIdentities.push_back(identity);
    }
    const bool positionFresh = raw["seen_pos"].isNull() ||
        (std::isfinite(raw["seen_pos"].as<float>()) && raw["seen_pos"].as<float>() >= 0 &&
         raw["seen_pos"].as<float>() <= config.maxPositionAgeSeconds);
    if (fresh && positionFresh && raw["lat"].is<double>() && raw["lon"].is<double>()) {
      const double lat=raw["lat"].as<double>(), lon=raw["lon"].as<double>();
      if (std::isfinite(lat) && std::isfinite(lon) && std::abs(lat)<=90 && std::abs(lon)<=180) {
        result.coverage.observe(distanceKm(config.latitude,config.longitude,lat,lon),
            config.candidateRadiusKm>0 ? config.candidateRadiusKm : config.radiusKm*2);
      }
    }
    if (config.trackedCallsign && fresh && positionFresh && !raw["seen_pos"].isNull() && result.tracked.size()<2 &&
        raw["lat"].is<double>() && raw["lon"].is<double>() &&
        std::isfinite(raw["lat"].as<double>()) && std::isfinite(raw["lon"].as<double>()) &&
        std::abs(raw["lat"].as<double>())<=90 && std::abs(raw["lon"].as<double>())<=180) {
      String call=raw["flight"] | "";call.trim();call.toUpperCase();
      if(routeCallsignMatches(config.trackedCallsign,call.c_str())) {
        ProcessingConfig tracking=config;tracking.candidateRadiusKm=40050;
        tracking.maximumAltitudeFt=0;tracking.hideSportAircraft=false;
        Aircraft target;
        if(aircraftFromJson(raw,tracking,target) && target.hasPosition &&
           std::isfinite(target.latitude) && std::isfinite(target.longitude) &&
           std::abs(target.latitude)<=90 && std::abs(target.longitude)<=180) {
          const float age=raw["seen_pos"] | 0.0f;
          target.positionEpoch=result.feedTimestamp>age ? result.feedTimestamp-static_cast<uint32_t>(age):0;
          result.tracked.push_back(std::move(target));
        }
      }
    }
    Aircraft aircraft;
    ProcessingConfig acquisition=config;
    const float normalRadius=config.candidateRadiusKm>0 ? config.candidateRadiusKm : config.radiusKm*2;
    if (config.routePrefetch) {
      const float speed=raw["gs"] | 0.0f;
      if (std::isfinite(speed) && speed>0)
        acquisition.candidateRadiusKm=std::max(normalRadius,
            config.radiusKm*2+speed*1.852f*RoutePrefetch::HorizonSeconds/3600);
    }
    if (aircraftFromJson(raw, acquisition, aircraft)) {
      if (config.routePrefetch && fresh) result.routeTargets.consider(aircraft,config);
      if (aircraft.emergency || aircraft.distanceKm<=normalRadius)
        result.candidates.push_back(std::move(aircraft));
    }
  }
  result.ok = true;
  { NetworkIoScope io; http.end(); }
  return result;
}
