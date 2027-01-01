#include "TrackingNavigation.hpp"
#include "TrackingDestination.hpp"
#include "FlightTrackingUi.hpp"
#include "FlightTracking.hpp"
#include "FlightRegions.hpp"
#include "AirportCoordinates.hpp"
#include "TemporaryPsram.hpp"
#ifdef FLIGHTWALL_TIMING_DIAG
#include "MatrixTimingDiagnostics.hpp"
#endif
#include "CrashDiagnostics.hpp"
#include "SafeNetwork.hpp"
#include "PsramTable.hpp"
#include "AircraftFinder.hpp"
#include "SimpleMatrixPages.hpp"
#include "ManualAircraftSelection.hpp"
#include "SiteProfiles.hpp"
#include "QuietMatrix.hpp"
#include "AirportBoard.hpp"
#include "AirportNames.hpp"
#include "SettingsProfiles.hpp"
#include "SettingsProfileNvs.hpp"
#include "SettingsProfileStorage.hpp"
#include "ConfigUi.hpp"
#include "NumericForm.hpp"
#include "WifiScan.hpp"
// Version generated: 2026-10-03 12:17:49 CEST (Europe/Berlin)
#include <Arduino.h>
#include <algorithm>
#include <ArduinoOTA.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <Wire.h>
#include <esp_system.h>
#include <esp_heap_caps.h>
#include <time.h>
#include <vector>
#include <utility>
#include <atomic>

#ifndef FLIGHTWALL_HAS_MATRIX
#define FLIGHTWALL_HAS_MATRIX 1
#endif

#ifndef FLIGHTWALL_MATRIX_HEIGHT
#define FLIGHTWALL_MATRIX_HEIGHT 32
#endif
static_assert(FLIGHTWALL_MATRIX_HEIGHT == 32 || FLIGHTWALL_MATRIX_HEIGHT == 64,
              "Supported matrix heights: 32 or 64");

#include <Adafruit_GFX.h>
#include <Adafruit_BME280.h>
#if FLIGHTWALL_HAS_MATRIX
#include <Adafruit_Protomatter.h>
#endif
#include "MqttSession.hpp"
#include "WindWarning.hpp"
#include "WeatherTrends.hpp"
#include "WeatherFallback.hpp"
#include "AdsbClient.hpp"
#include "AdsbPeerPacing.hpp"
#include "AircraftProcessor.hpp"
#include "AirlineNames.hpp"
#include "CallsignClassifier.hpp"
#include "Geo.hpp"
#include "RadarTrailStorage.hpp"
#include "RadarSweep.hpp"
#include "RadarIdle.hpp"
#include "RadarRadius.hpp"
#if FLIGHTWALL_HAS_MATRIX
#include "MatrixRain.hpp"
#include "ChristmasIdle.hpp"
#include "MatrixOrientation.hpp"
#include "AutoMatrixOrientation.hpp"
#endif
#include "LargeMatrixLayout.hpp"
#include "RouteClient.hpp"
#include "StatusLed.hpp"
#include "SiteName.hpp"
#include "BootScreen.hpp"
#include "NetworkRecovery.hpp"
#include "NetworkIo.hpp"
#include "UnknownCodes.hpp"
#include "LookupOverrides.hpp"
#include "LookupStorage.hpp"
#include "WebDisplay.hpp"
#include "secrets.h"

#ifndef OTA_PASSWORD
#define OTA_PASSWORD ""
#endif
#ifndef MQTT_PASSWORD
#define MQTT_PASSWORD ""
#endif

constexpr uint16_t MATRIX_WIDTH = 128; // Physical HUB75/DMA width stays fixed.
std::atomic<bool> matrixReducedWidth{false};
#if FLIGHTWALL_HAS_MATRIX
// Legacy/manual fallback remains persisted; effective sensor rotation is RAM-only.
std::atomic<bool> matrixRotation180{false}, matrixEffectiveRotation180{false};
std::atomic<uint8_t> matrixOrientationMode{AutoMatrixOrientation::Normal};
std::atomic<bool> matrixAutoInvert{false}, orientationSensorAvailable{false}, orientationStable{false};
std::atomic<uint8_t> orientationSensorAddress{0};
std::atomic<float> orientationX{NAN}, orientationY{NAN}, orientationZ{NAN};
AutoMatrixOrientation::Lis3dh orientationSensor;
AutoMatrixOrientation::Detector orientationDetector;
std::atomic<bool> brightnessButtonsEnabled{true};
#endif
int16_t matrixLayoutWidth() {
#if FLIGHTWALL_HAS_MATRIX
  return matrixReducedWidth.load(std::memory_order_relaxed) ? 125 : MATRIX_WIDTH;
#else
  return MATRIX_WIDTH;
#endif
}
#if defined(FLIGHTWALL_SMALL_MATRIX_TIMING_TEST)
static_assert(FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32,
              "Small matrix timing test requires the 128x32 matrix");
#endif
#if !defined(FLIGHTWALL_FOUR_BITPLANE_TEST)
constexpr uint8_t BIT_DEPTH = FLIGHTWALL_HAS_MATRIX ? 4 : 3;
constexpr char APP_VERSION[] = "3.6.1-dual-target.150";
constexpr char BUILD_TIMESTAMP[] = "2026-12-31 current wind direction in gust warning";
#else
static_assert(FLIGHTWALL_HAS_MATRIX &&
                  (FLIGHTWALL_MATRIX_HEIGHT == 64 ||
#if defined(FLIGHTWALL_SMALL_MATRIX_TIMING_TEST)
                   FLIGHTWALL_MATRIX_HEIGHT == 32
#else
                   false
#endif
                  ),
              "Four-bitplane experiment is only for the 128x64 matrix or explicit 128x32 test");
constexpr uint8_t BIT_DEPTH = 4;
#if defined(FLIGHTWALL_S3_TIMER_13US)
constexpr char APP_VERSION[] = "3.6.1-dual-target.148-b4-dmaprep13";
constexpr char BUILD_TIMESTAMP[] = "2026-12-29 prepared DMA with 13us PWM floor";
#elif defined(FLIGHTWALL_S3_TIMER_14US)
constexpr char APP_VERSION[] = "3.6.1-dual-target.148-b4-dmaprep14";
constexpr char BUILD_TIMESTAMP[] = "2026-12-29 prepared DMA with 14us PWM floor";
#elif defined(FLIGHTWALL_S3_TIMER_15US)
constexpr char APP_VERSION[] = "3.6.1-dual-target.148-b4-dmaprep15";
constexpr char BUILD_TIMESTAMP[] = "2026-12-29 prepared DMA with 15us PWM floor";
#elif defined(FLIGHTWALL_S3_TIMER_16US)
constexpr char APP_VERSION[] = "3.6.1-dual-target.148-b4-dmaprep16";
constexpr char BUILD_TIMESTAMP[] = "2026-12-29 prepared DMA with 16us PWM floor";
#elif defined(FLIGHTWALL_S3_PREPARE_BEFORE_TIMER)
constexpr char APP_VERSION[] = "3.6.1-dual-target.148-b4-dmaprep1";
constexpr char BUILD_TIMESTAMP[] = "2026-12-29 DMA preparation before PWM timer";
#elif defined(FLIGHTWALL_S3_FAST_TIMER)
constexpr char APP_VERSION[] = "3.6.1-dual-target.148-b4-timerfast1";
constexpr char BUILD_TIMESTAMP[] = "2026-12-29 deterministic ESP32-S3 fast timer";
#elif defined(FLIGHTWALL_TIMING_DIAG)
constexpr char APP_VERSION[] = "3.6.1-dual-target.148-b4-timing1";
constexpr char BUILD_TIMESTAMP[] = "2026-12-29 sampled bitplane timer and DMA diagnostics";
#else
constexpr char APP_VERSION[] = "3.6.1-dual-target.148-b4-test";
constexpr char BUILD_TIMESTAMP[] = "2026-12-29 full FlightWall four-bitplane experiment";
#endif
#endif
#if FLIGHTWALL_HAS_MATRIX
constexpr char DEVICE_NAME[] = "FlightWall MatrixPortal";
#if FLIGHTWALL_MATRIX_HEIGHT == 64
constexpr char DEVICE_VARIANT[] = "matrixportal_s3_128x64";
#else
constexpr char DEVICE_VARIANT[] = "matrixportal_s3";
#endif
constexpr char DEVICE_HOSTNAME[] = "matrixportal";
#else
constexpr char DEVICE_NAME[] = "FlightWall ESP32-S3 Server";
constexpr char DEVICE_VARIANT[] = "esp32s3_n16r8_headless";
constexpr char DEVICE_HOSTNAME[] = "flightwall-server";
#endif
constexpr uint8_t PAGE_COUNT = 8;
constexpr uint8_t BUTTON_UP_PIN = 6;
constexpr uint8_t BUTTON_DOWN_PIN = 7;
constexpr uint32_t WIFI_RETRY_MS = 60000;
NetworkRecovery networkRecovery;
constexpr char WIFI_SETUP_AP_PREFIX[] = "FlightWall-Setup";
constexpr char WIFI_SETUP_AP_PASSWORD[] = "flightwall";
constexpr uint32_t POLL_INTERVAL_MS = 5000;
constexpr uint32_t ADSB_PREFERRED_RETRY_MS = 60000;
constexpr uint32_t DEFAULT_PAGE_INTERVAL_MS = 5000;
constexpr uint8_t DEFAULT_RADAR_SWEEP_INTERVAL_SECONDS = 5;
constexpr uint32_t PAGE_TRANSITION_MS = 350;
constexpr uint32_t STALE_AFTER_MS = 20000;
constexpr uint32_t EMERGENCY_PAGE_DURATION_MS = 5000;
constexpr uint32_t EMERGENCY_ROTATION_MS = 10000;
constexpr uint32_t EMERGENCY_TEST_DURATION_MS = 120000;
constexpr uint32_t BUTTON_DEBOUNCE_MS = 150;
constexpr uint32_t BRIGHTNESS_MESSAGE_MS = 1200;
constexpr uint32_t IDLE_BLINK_HALF_PERIOD_MS = 3000;
constexpr uint32_t LIGHT_SENSOR_INTERVAL_MS = 2000;
constexpr uint32_t LIGHT_SENSOR_RETRY_MS = 10000;
constexpr uint8_t LIGHT_SENSOR_FAILURE_LIMIT = 3;

// BH1750 soldered connection: A1/GPIO 3 = SDA, A2/GPIO 9 = SCL.
// STEMMA QT remains an alternative with SDA 16 and SCL 17.
constexpr int8_t LIGHT_SENSOR_SDA_PIN = 3;
constexpr int8_t LIGHT_SENSOR_SCL_PIN = 9;
// ADD open/LOW uses 0x23; ADD connected to 3.3 V uses 0x5C.
// Both addresses are probed automatically, starting with this one.
constexpr uint8_t BH1750_PREFERRED_ADDRESS = 0x23;
constexpr uint8_t BH1750_ALTERNATE_ADDRESS = 0x5C;
constexpr int8_t STEMMA_SDA_PIN = 16;
constexpr int8_t STEMMA_SCL_PIN = 17;
constexpr uint8_t BME280_PREFERRED_ADDRESS = 0x76;
constexpr uint8_t BME280_ALTERNATE_ADDRESS = 0x77;
constexpr uint32_t ENVIRONMENT_SENSOR_INTERVAL_MS = 5000;
constexpr uint32_t ENVIRONMENT_SENSOR_RETRY_MS = 15000;
constexpr uint8_t ENVIRONMENT_SENSOR_FAILURE_LIMIT = 3;
constexpr float MOLD_HUMIDITY_ELEVATED_PERCENT = 60.0f;
constexpr float MOLD_HUMIDITY_HIGH_PERCENT = 65.0f;
constexpr float MOLD_HUMIDITY_ACUTE_PERCENT = 75.0f;
constexpr uint32_t MOLD_HIGH_DELAY_MS = 30UL * 60UL * 1000UL;
constexpr uint32_t MOLD_CLEAR_DELAY_MS = 15UL * 60UL * 1000UL;
constexpr uint32_t MQTT_RETRY_MS = 15000;
constexpr uint32_t MQTT_VALUE_STALE_MS = 15UL * 60UL * 1000UL;
constexpr char DEFAULT_MQTT_HOST[] = "srv-mqtt.fritz.box";
constexpr uint16_t DEFAULT_MQTT_PORT = 1883;
constexpr char DEFAULT_MQTT_USER[] = "peter";
constexpr char DEFAULT_WIND_DIRECTION_TOPIC[] = "zons/weather/windDir";
constexpr char DEFAULT_WIND_SPEED_TOPIC[] = "zons/weather/windSpeed_kph";
constexpr char DEFAULT_WIND_GUST_TOPIC[] = "zons/weather/windGust_kph";
constexpr char DEFAULT_RAIN_TOPIC[] = "zons/weather/rain24_cm";

// Only aircraft at or inside this distance are shown. Change this value to
// adjust the local display radius without modifying the FlightWall server.
constexpr float DEFAULT_DISPLAY_RADIUS_KM = 10.0f;
constexpr float DEFAULT_FAR_ELEVATION_DEG = 30.0f;
// Viewing-direction geometry. The zenith angle is measured from straight up.
constexpr float DIRECTLY_ABOVE_ZENITH_DEG = 10.0f;
constexpr float ABOVE_ZENITH_DEG = 30.0f;
constexpr float ZENITH_HYSTERESIS_DEG = 2.0f;

constexpr char DEFAULT_ADSB_URL[] =
    "http://t-eddl146.fritz.box:8080/data/aircraft.json";
constexpr char ADSB_FI_BASE_URL[] = "https://opendata.adsb.fi/api/v3";
constexpr char DEFAULT_ROUTE_URL[] = "http://adsb.im/api/0/routeset";
constexpr double DEFAULT_SITE_LATITUDE = 51.122500;
constexpr double DEFAULT_SITE_LONGITUDE = 6.839444;
constexpr float DEFAULT_VIEW_HEADING = 322.0f;
constexpr int DEFAULT_MAXIMUM_ALTITUDE_FT = 15000;
constexpr char LOCAL_TIME_ZONE[] = "CET-1CEST,M3.5.0,M10.5.0/3";
constexpr char NTP_SERVER_PRIMARY[] = "pool.ntp.org";
constexpr char NTP_SERVER_SECONDARY[] = "time.cloudflare.com";
// Preserve the seven existing brightness presets and saved indices.
// Color channels are quantized into the four available matrix bitplanes.
constexpr uint8_t BRIGHTNESS_LEVELS[] = {14, 29, 43, 57, 71, 86, 100};
constexpr uint8_t BRIGHTNESS_LEVEL_COUNT =
    sizeof(BRIGHTNESS_LEVELS) / sizeof(BRIGHTNESS_LEVELS[0]);

#if FLIGHTWALL_HAS_MATRIX
#if FLIGHTWALL_MATRIX_HEIGHT == 64
// This 128x64 ICN2037BP panel wires red and blue opposite to the 32-row panels.
// Protomatter order: R1, G1, B1, R2, G2, B2.
uint8_t rgbPins[] = {40, 41, 42, 37, 39, 38};
#else
uint8_t rgbPins[] = {42, 41, 40, 38, 39, 37};
#endif
#if FLIGHTWALL_MATRIX_HEIGHT == 64
// E must be routed to HUB75 pin 8 on this panel; verify the clone jumper.
uint8_t addrPins[] = {45, 36, 48, 35, 21};
#else
uint8_t addrPins[] = {45, 36, 48, 35};
#endif
constexpr uint8_t clockPin = 2;
constexpr uint8_t latchPin = 47;
constexpr uint8_t oePin = 14;
Adafruit_Protomatter matrix(
    MATRIX_WIDTH, BIT_DEPTH, 1, rgbPins, sizeof(addrPins), addrPins,
    clockPin, latchPin, oePin, true);
#else
// Retain the common drawing code without allocating a HUB75 framebuffer or
// using the ESP32-S3 LCD/DMA peripheral. Headless builds never call it.
class HeadlessDisplay final : public Adafruit_GFX {
 public:
  HeadlessDisplay() : Adafruit_GFX(MATRIX_WIDTH, 32) {}
  void drawPixel(int16_t, int16_t, uint16_t) override {}
  void show() {}
  uint32_t getFrameCount() const { return 0; }
  uint16_t color565(uint8_t red, uint8_t green, uint8_t blue) const {
    return ((red & 0xF8) << 8) | ((green & 0xFC) << 3) | (blue >> 3);
  }
};
HeadlessDisplay matrix;
#endif
constexpr uint16_t AIRPORT_TEXT_CANVAS_WIDTH = 128 * 6;
GFXcanvas1 airportTextCanvas(AIRPORT_TEXT_CANVAS_WIDTH, 8);
TwoWire environmentWire(1);
Adafruit_BME280 environmentSensor;

struct FlightData {
  bool tracked = false;
  uint32_t finderSelectionRevision = 0;
  uint32_t finderRequestedAt = 0;
  bool available = false;
  bool emergency = false;
  bool hasPosition = false;
  bool onGround = false;
  String hex;
  String flight;
  String squawk;
  String airline;
  String type;
  String typeDescription;
  String specialType;
  String direction;
  String verticalMotion;
  String motion;
  String selectionReason;
  String origin;
  String destination;
  String routeCodes;
  String routeNames;
  String originName;
  String destinationName;
  float distanceKm = NAN;
  float altitudeFt = NAN;
  float speedKmh = NAN;
  float cpaKm = NAN;
  float cpaMinutes = NAN;
  uint32_t cpaReferenceMs = 0;
  float verticalRateFpm = NAN;
  float bearing = NAN;
  float relativeBearing = NAN;
  float courseDegrees = NAN;
  uint8_t emergencyCount = 0;
  uint8_t emergencyIndex = 0;
};

FlightData flight;
FlightData networkFlight;
struct TrackingView {
  bool active=false,seen=false;uint32_t seenAt=0;
  FlightTracking::Phase phase=FlightTracking::Phase::Unknown;
  char callsign[13]={},airport[8]={};FlightRegions::Place place;
  TrackingNavigation::Values navigation;
  TrackingDestination::Value destination;
};
TrackingView networkTrackingView,displayTrackingView;
#ifdef FLIGHTWALL_TIMING_DIAG
PsramTable<FwTimingSnapshot,1> matrixTimingWebSnapshot,matrixTimingDisplaySnapshot;
#endif
FlightTracking::Tracker flightTracker;
PsramTable<Aircraft,1> trackedAircraft;
TrackingNavigation::Cache trackingNavigationCache;
FlightRegions::Place trackingPlace;
char trackingAirport[8]={};
uint32_t trackingLocalSeen=0,trackingLastQuery=0;
bool trackingAlternate=false;int trackingHttp=0;
String trackingError,trackingSource;


struct RadarPoint {
  float distanceKm = 0.0F;
  float bearing = 0.0F;
  uint8_t flags = 0;
  uint64_t identity = 0;
};

constexpr uint8_t RADAR_POINT_SELECTED = 0x01;
constexpr uint8_t RADAR_POINT_SPECIAL = 0x02;
constexpr uint8_t RADAR_POINT_EMERGENCY = 0x04;
constexpr uint8_t RADAR_POINT_GROUND = 0x08;
constexpr uint8_t RADAR_POINT_OUTSIDE_RADIUS = 0x10;
constexpr size_t RADAR_POINT_LIMIT = 64;
RadarPoint radarPoints[RADAR_POINT_LIMIT];
RadarPoint networkRadarPoints[RADAR_POINT_LIMIT];
size_t radarPointCount = 0;
size_t networkRadarPointCount = 0;
RadarTrailStorage *radarTrailStorage = nullptr;
bool radarTrailsEnabled = true;
std::atomic<bool> radarHideGround{false};
#if FLIGHTWALL_HAS_MATRIX
std::atomic<bool> radarShowRadius{true};
#endif
// A separate display-core copy avoids reading configuration during rendering.
bool displayedRadarTrailsEnabled = true;

constexpr int32_t CPA_COUNTDOWN_HORIZON_SECONDS = 3 * 60;

int32_t cpaCountdownSeconds(const FlightData &value) {
  if (!value.available || value.motion == "departing" ||
      isnan(value.cpaMinutes) || !value.cpaReferenceMs) return -1;
  const int32_t initial = static_cast<int32_t>(roundf(value.cpaMinutes * 60.0f));
  if (initial < 0 || initial > CPA_COUNTDOWN_HORIZON_SECONDS) return -1;
  const int32_t elapsed = static_cast<int32_t>(
      (millis() - value.cpaReferenceMs) / 1000UL);
  const int32_t remaining = initial - elapsed;
  return remaining >= 0 ? remaining : -1;
}

String cpaCountdownText(const FlightData &value, bool compact = false) {
  const int32_t seconds = cpaCountdownSeconds(value);
  if (seconds < 0) return "";
  if (seconds < 60) return String(seconds) + "s";
  const int32_t minutes = seconds / 60;
  const int32_t rest = seconds % 60;
  if (compact) return String(minutes) + "m" + String(rest) + "s";
  return String(minutes) + ":" + (rest < 10 ? "0" : "") + String(rest);
}
uint32_t lastWiFiAttempt = 0;
uint32_t lastPoll = 0;
uint8_t routePrefetchCandidates=0;
uint32_t routePrefetchOperations=0;
uint32_t lastSuccessfulPoll = 0;
uint32_t networkLastSuccessfulPoll = 0;
uint32_t lastAdsbAttempt = 0;
uint32_t lastAdsbSuccess = 0;
uint32_t lastFeedTimestamp = 0;
String lastError = "WARTE AUF DATEN";
String networkLastError = "WARTE AUF DATEN";
String lastAdsbError = "WARTE AUF DATEN";
String lastRouteError;
Preferences preferences;
WebServer webServer(80);
DNSServer setupDnsServer;
SemaphoreHandle_t flightMutex;
SemaphoreHandle_t preferencesMutex;
SemaphoreHandle_t weatherMutex;
TaskHandle_t networkTaskHandle = nullptr;
TaskHandle_t displayTaskHandle = nullptr;
TaskHandle_t webTaskHandle = nullptr;
TaskHandle_t mqttTaskHandle = nullptr;
SemaphoreHandle_t applicationMutex = nullptr;
// Both tasks serialize application/cache/lookup/journal state. The worker
// releases this lock only around IO on its private HTTP/TLS/JSON objects.
class ApplicationStateLock {
 public:
  ApplicationStateLock() { xSemaphoreTake(applicationMutex, portMAX_DELAY); }
  ~ApplicationStateLock() { xSemaphoreGive(applicationMutex); }
};
uint32_t applicationRevision = 0;
uint32_t operationRevision = 0;
bool pollRequested = false;
ManualAircraftSelection manualAircraftSelection;
bool outboundIoActive = false;
void noteWebMutation() { ++applicationRevision; pollRequested = true; }
void pulseWebActivity() {
  pulseHttpActivity();
  if (webServer.method() == HTTP_POST && webServer.uri() != "/test-route" &&
      webServer.uri() != "/test-adsb" && webServer.uri() != "/test-mqtt" && webServer.uri() != "/api/wifi-scan")
    noteWebMutation();
}
void releaseApplicationForIo() {
  configASSERT(!outboundIoActive);
  configASSERT(xSemaphoreGetMutexHolder(applicationMutex) == xTaskGetCurrentTaskHandle());
  outboundIoActive = true;
  xSemaphoreGive(applicationMutex);
}
void acquireApplicationAfterIo() {
  xSemaphoreTake(applicationMutex, portMAX_DELAY);
  configASSERT(outboundIoActive);
  outboundIoActive = false;
}
bool applicationOperationCancelled() { return operationRevision != applicationRevision; }

enum class ManualJobKind : uint8_t { None, Adsb, Route, Mqtt };
struct ManualNetworkJob {
  uint32_t id = 0;
  uint32_t revision = 0;
  uint32_t lastStepMs = 0;
  ManualJobKind kind = ManualJobKind::None;
  bool queued = false, running = false, done = false;
  String callsign, url;
  double latitude = 0, longitude = 0;
  bool fallback = true;
  PsramBuffer page;
  int status = 200;
} manualNetworkJob;

enum class NetworkPhase : uint8_t {
  Unknown,
  Idle,
  Web,
  Ota,
  Mqtt,
  Wifi,
  Adsb,
  Route,
  Flash,
  Count
};

constexpr uint32_t NETWORK_PHASE_RTC_MAGIC = 0x46574E50;  // "FWNP"
RTC_DATA_ATTR uint32_t rtcNetworkPhaseMagic = 0;
RTC_DATA_ATTR uint8_t rtcNetworkPhase =
    static_cast<uint8_t>(NetworkPhase::Unknown);
NetworkPhase activeNetworkPhase = NetworkPhase::Idle;
NetworkPhase previousResetNetworkPhase = NetworkPhase::Unknown;
uint32_t networkPhaseMaxMs[static_cast<size_t>(NetworkPhase::Count)] = {};

const char *networkPhaseName(NetworkPhase phase) {
  switch (phase) {
    case NetworkPhase::Idle: return "Idle";
    case NetworkPhase::Web: return "Webserver";
    case NetworkPhase::Ota: return "OTA";
    case NetworkPhase::Mqtt: return "MQTT";
    case NetworkPhase::Wifi: return "WLAN";
    case NetworkPhase::Adsb: return "ADS-B";
    case NetworkPhase::Route: return "Route";
    case NetworkPhase::Flash: return "Flash";
    default: return "unbekannt";
  }
}

class NetworkPhaseScope {
 public:
  explicit NetworkPhaseScope(NetworkPhase phase)
      : phase_(phase), previous_(activeNetworkPhase), started_(millis()) {
    activeNetworkPhase = phase_;
    rtcNetworkPhaseMagic = NETWORK_PHASE_RTC_MAGIC;
    rtcNetworkPhase = static_cast<uint8_t>(phase_);
  }

  ~NetworkPhaseScope() {
    const uint32_t elapsed = millis() - started_;
    const size_t index = static_cast<size_t>(phase_);
    if (index < static_cast<size_t>(NetworkPhase::Count) &&
        elapsed > networkPhaseMaxMs[index]) {
      networkPhaseMaxMs[index] = elapsed;
    }
    activeNetworkPhase = previous_;
    rtcNetworkPhase = static_cast<uint8_t>(previous_);
  }

 private:
  NetworkPhase phase_;
  NetworkPhase previous_;
  uint32_t started_;
};

void initializeNetworkDiagnostics() {
  if (esp_reset_reason() == ESP_RST_TASK_WDT &&
      rtcNetworkPhaseMagic == NETWORK_PHASE_RTC_MAGIC &&
      rtcNetworkPhase < static_cast<uint8_t>(NetworkPhase::Count)) {
    previousResetNetworkPhase = static_cast<NetworkPhase>(rtcNetworkPhase);
  }
  rtcNetworkPhaseMagic = NETWORK_PHASE_RTC_MAGIC;
  rtcNetworkPhase = static_cast<uint8_t>(NetworkPhase::Idle);
  activeNetworkPhase = NetworkPhase::Idle;
}

String networkPhaseTimingText() {
  String text;
  for (uint8_t raw = static_cast<uint8_t>(NetworkPhase::Web);
       raw < static_cast<uint8_t>(NetworkPhase::Count); ++raw) {
    if (text.length()) text += " / ";
    const NetworkPhase phase = static_cast<NetworkPhase>(raw);
    text += String(networkPhaseName(phase)) + " " +
            String(networkPhaseMaxMs[raw]) + " ms";
  }
  return text;
}
bool webServerStarted = false;
bool webServerConfigured = false;
bool otaStarted = false;
bool wifiWasConnected = false;
volatile bool wifiSetupAccessPointActive = false;
bool wifiSettingsChanged = false;
String wifiSettingsError;
String wifiSsid = WIFI_SSID;
String wifiPassword = WIFI_PASSWORD;
bool otaSettingsChanged = false;
String otaSettingsError;
String otaPassword = OTA_PASSWORD;
String wifiSetupAccessPointSsid;
bool wifiScanRequested = false;
WifiSurvey wifiSurvey;
PsramBuffer wifiScanResultJson;
uint32_t wifiReconnectCount = 0;
uint32_t webServerStartCount = 0;
uint32_t lastWifiDisconnect = 0;
uint32_t otaRebootAt = 0;
uint32_t manualRebootAt = 0;
volatile bool otaInProgress = false;
volatile bool otaPreparing = false;
volatile bool routeCacheWritePreparing = false;
volatile bool routeCacheWriteInProgress = false;
volatile bool settingsWritePreparing = false;
volatile bool settingsWriteInProgress = false;
volatile bool buttonSettingsWritePending = false;
uint8_t statusLedBrightnessMode = 1;
volatile uint32_t statusLedErrorUntil = 0;
volatile uint8_t displayTestCommand = 0;
volatile bool displayTestActive = false;
uint32_t displayTestStarted = 0;
bool otaUploadValid = false;
size_t otaBytesWritten = 0;
String otaErrorMessage;
#if FLIGHTWALL_HAS_MATRIX
std::atomic<bool> aircraftFinderEnabled{false};
std::atomic<uint32_t> finderRequestRevision{0}, finderRequestedAt{0};
AircraftFinder::Overlay aircraftFinderOverlay;
std::atomic<bool> quietMatrixDim{false};
#endif
uint8_t brightnessIndex = 1;
uint8_t manualBrightnessIndex = 1;
bool automaticBrightnessEnabled = true;
bool lightSensorAvailable = false;
uint8_t lightSensorAddress = 0;
uint8_t lightSensorFailures = 0;
float filteredLux = NAN;
uint32_t lastLightSensorRead = 0;
uint32_t lastLightSensorProbe = 0;
bool environmentSensorAvailable = false;
bool environmentSensorOnStemma = false;
uint8_t environmentSensorAddress = 0;
uint8_t environmentSensorFailures = 0;
WeatherFallback::Samples localClimate, mqttClimate;
struct WeatherSnapshot {
  float values[3] = {NAN, NAN, NAN};
  WeatherTrends::Result trends[3]{};
  WeatherFallback::Source sources[3]{};
  uint32_t updated[3]{};
  uint32_t epoch = 0;
};
PsramTable<WeatherTrends::History, 3> weatherTrendHistory;
WeatherSnapshot displayWeatherSnapshot, sharedWeatherSnapshot;
std::atomic<uint32_t> weatherTrendEpoch{0};
WeatherFallback::Resolved resolvedClimate;
std::atomic<bool> outdoorClimateInUse{false};
float mqttWeatherElevationM = 40.0f;
float ambientTemperatureC = NAN;
float relativeHumidityPercent = NAN;
float stationPressureHpa = NAN;
float airPressureHpa = NAN;
float dewPointC = NAN;
float moldCriticalSurfaceTemperatureC = NAN;
enum class MoldRiskLevel : uint8_t { Unavailable, Normal, Elevated, High };
MoldRiskLevel moldRiskLevel = MoldRiskLevel::Unavailable;
uint32_t elevatedHumiditySince = 0;
uint32_t highHumiditySince = 0;
uint32_t lowHumiditySince = 0;
uint32_t lastEnvironmentSensorRead = 0;
uint32_t lastEnvironmentSensorProbe = 0;
uint32_t lastButtonEvent = 0;
uint32_t brightnessMessageUntil = 0;
String brightnessMessageTitle = "HELLIGKEIT";
String brightnessMessageValue;
volatile uint8_t pendingButtonEvents = 0;
bool displayEnabled = true;
bool uiEnglish = false;
bool environmentIdleDisplayEnabled = true;
#if FLIGHTWALL_HAS_MATRIX
std::atomic<bool> matrixRainEnabled{false};
MatrixRain::Animation matrixRainAnimation;
std::atomic<uint32_t> airportBoardSetting{AirportBoard::DefaultCode};
std::atomic<bool> christmasIdleEnabled{false};
std::atomic<bool> christmasPterosaurEnabled{false};
std::atomic<bool> christmasUnicornEnabled{false};
ChristmasIdle::Animation christmasIdleAnimation, christmasPreviewAnimation;
std::atomic<uint8_t> christmasPreviewRequest{0};
ChristmasIdle::Figure christmasPreviewFigure = ChristmasIdle::Figure::None;
uint32_t christmasPreviewStarted = 0;
bool christmasPreviewFromRight = false;
#endif
bool mqttWeatherEnabled = true;
std::atomic<bool> windWarningEnabled{false};
std::atomic<uint16_t> windWarningThreshold{WindWarning::DefaultThreshold};
WindWarning::State windWarningState;
std::atomic<bool> windWarningResetRequested{false};
uint32_t consumedWindGustSequence=0;
String mqttHost = DEFAULT_MQTT_HOST;
uint16_t mqttPort = DEFAULT_MQTT_PORT;
String mqttUser = DEFAULT_MQTT_USER;
String mqttPassword = MQTT_PASSWORD;
String windDirectionTopic = DEFAULT_WIND_DIRECTION_TOPIC;
String windSpeedTopic = DEFAULT_WIND_SPEED_TOPIC;
String windGustTopic = DEFAULT_WIND_GUST_TOPIC;
String rainTopic = DEFAULT_RAIN_TOPIC;
String mqttTemperatureTopic = "zons/weather/outTemp_C";
String mqttHumidityTopic = "zons/weather/outHumidity";
String mqttPressureTopic = "zons/weather/pressure_mbar";
String mqttDewPointTopic = "zons/weather/dewpoint_C";
bool mqttConnected = false;
uint32_t lastMqttAttempt = 0;
uint32_t lastMqttMessage = 0;
uint32_t mqttReconnectCount = 0;
String mqttLastError = "NOCH NICHT VERBUNDEN";
uint32_t mqttConfigRevision = 0;
bool mqttIoActive = false;
MqttReport mqttRuntimeReport;
MqttSettings requestedMqttTest;
MqttSettings storedMqttSettings();
uint32_t mqttTestRevision = 0;
class MqttIoScope {
 public:
  MqttIoScope() { configASSERT(!mqttIoActive);configASSERT(xSemaphoreGetMutexHolder(applicationMutex)==xTaskGetCurrentTaskHandle());mqttIoActive=true; xSemaphoreGive(applicationMutex); }
  ~MqttIoScope() { xSemaphoreTake(applicationMutex,portMAX_DELAY); mqttIoActive=false; }
  MqttIoScope(const MqttIoScope&) = delete;
  MqttIoScope &operator=(const MqttIoScope&) = delete;
};
float windDirectionDegrees = NAN;
bool windWarningDirectionValid = false; // Protected by weatherMutex.
float windSpeedKph = NAN;
float windGustKph = NAN;
float rain24Mm = NAN;
uint32_t windDirectionUpdated = 0;
uint32_t windSpeedUpdated = 0;
uint32_t windGustUpdated = 0;
uint32_t rainUpdated = 0;
bool quietHoursEnabled = false;
uint16_t quietHoursStartMinutes = 23 * 60 + 55;
uint16_t quietHoursEndMinutes = 5 * 60 + 55;
float displayRadiusKm = DEFAULT_DISPLAY_RADIUS_KM;
float observerElevationM = 0.0f;
float farDirectionElevationDeg = DEFAULT_FAR_ELEVATION_DEG;
uint32_t pageIntervalMs = DEFAULT_PAGE_INTERVAL_MS;
float lowLuxThreshold = 20.0f;
float highLuxThreshold = 800.0f;
String adsbUrl1 = DEFAULT_ADSB_URL;
String adsbUrl2;
uint8_t activeAdsbSource = 0;
uint8_t currentAdsbSource = 0;
bool automaticAdsbFailover = true;
uint32_t adsbFailoverSince = 0;
uint32_t lastPreferredAdsbProbe = 0;
bool adsbPollDeferred=false;
uint32_t adsbDeferredMs=100;
AdsbSourcePolicy::Record adsbSourceDiagnostics[3];
String routeUrl = DEFAULT_ROUTE_URL;
String siteName;
SiteProfiles &siteProfiles() { static SiteProfiles profiles; return profiles; }
SettingsProfiles &settingsProfiles() { static SettingsProfiles profiles; return profiles; }
bool settingsProfilesStorageError = false;
std::atomic<bool> bootShowIp{true};
bool bootScreenVisible = false;
#if FLIGHTWALL_HAS_MATRIX
BootScreenState bootScreen;
String bootHeadingText;
String bootSiteText; // Snapshot after loading settings, before other tasks start.
#endif
double siteLatitude = DEFAULT_SITE_LATITUDE;
double siteLongitude = DEFAULT_SITE_LONGITUDE;
float viewHeading = DEFAULT_VIEW_HEADING;
bool routesEnabled = true;
bool adsbDbFallbackEnabled = true;
bool hideSportAircraft = true;
bool altitudeFilterEnabled = false;


const char *uiText(const char *german, const char *english) {
  return uiEnglish ? english : german;
}
int maximumAltitudeFt = DEFAULT_MAXIMUM_ALTITUDE_FT;
AdsbClient adsbClient("");
RouteClient routeClient;
String routedFlight;
RouteResult currentRoute;
String selectedEmergencyHex;
uint32_t emergencySelectionStarted = 0;
String emergencyTestCode;
uint8_t emergencyTestCount = 0;
uint32_t emergencyTestUntil = 0;
uint32_t lastRouteAttempt = 0;
size_t lastReceivedAircraft = 0;
size_t lastCandidateAircraft = 0;

struct RouteObservation {
  String callsign;
  String hex;
  uint32_t lastSeenMs = 0;
};
constexpr size_t ROUTE_OBSERVATION_SLOTS = 16;
constexpr uint32_t ROUTE_SESSION_GAP_MS = 30U * 60U * 1000U;
RouteObservation routeObservations[ROUTE_OBSERVATION_SLOTS];
size_t nextRouteObservationSlot = 0;

bool routeObservationRequiresRefresh(const Aircraft& aircraft,
                                     uint32_t nowMs) {
  if (aircraft.flight.isEmpty()) return false;
  RouteObservation* observation = nullptr;
  for (RouteObservation& candidate : routeObservations) {
    if (candidate.callsign == aircraft.flight) {
      observation = &candidate;
      break;
    }
  }
  if (observation == nullptr) {
    observation = &routeObservations[
        nextRouteObservationSlot++ % ROUTE_OBSERVATION_SLOTS];
    *observation = {};
    observation->callsign = aircraft.flight;
  }
  const bool returnedAfterGap = observation->lastSeenMs != 0 &&
      nowMs - observation->lastSeenMs >= ROUTE_SESSION_GAP_MS;
  const bool aircraftChanged = !observation->hex.isEmpty() &&
      !aircraft.hex.isEmpty() && observation->hex != aircraft.hex;
  observation->hex = aircraft.hex;
  observation->lastSeenMs = nowMs;
  return returnedAfterGap || aircraftChanged;
}

enum class SpecialStatisticCategory : uint8_t {
  Emergency7500,
  Emergency7600,
  Emergency7700,
  GermanAirforce,
  Military,
  FederalPolice,
  Police,
  Government,
  Helicopter,
  Airship,
  A380,
  Other,
  Count
};

struct SeenSpecialAircraft {
  uint64_t identity = 0;
  SpecialStatisticCategory category = SpecialStatisticCategory::Other;
};

constexpr size_t SPECIAL_AIRCRAFT_TRACKING_LIMIT = 256;
PsramTable<SeenSpecialAircraft, SPECIAL_AIRCRAFT_TRACKING_LIMIT> seenSpecialAircraft;
size_t seenSpecialAircraftCount = 0;
uint32_t specialAircraftCounts[
    static_cast<size_t>(SpecialStatisticCategory::Count)] = {};
bool specialAircraftTrackingLimitReached = false;
constexpr size_t OBSERVED_AIRCRAFT_TRACKING_LIMIT = 4096;
PsramTable<uint64_t, OBSERVED_AIRCRAFT_TRACKING_LIMIT> seenAircraft;
size_t seenAircraftCount = 0;
bool aircraftTrackingLimitReached = false;
uint32_t dailyStatisticsDate = 0;
time_t dailyStatisticsStarted = 0;

struct DailyJournalEntry {
  uint64_t identity = 0;
  time_t firstSeen = 0;
  time_t lastSeen = 0;
  PsramText hex;
  PsramText flight;
  PsramText airline;
  PsramText type;
  PsramText typeDescription;
  PsramText specialType;
  PsramText squawk;
  PsramText routeCodes;
  PsramText routeNames;
  PsramText selectionReason;
  float minimumDistanceKm = NAN;
  float minimumCpaKm = NAN;
  float altitudeFt = NAN;
};

constexpr size_t DAILY_JOURNAL_LIMIT = 256;
constexpr size_t DAILY_JOURNAL_STATUS_ROWS = 64;
PsramTable<DailyJournalEntry, DAILY_JOURNAL_LIMIT> dailyJournal;
size_t dailyJournalCount = 0;
bool dailyJournalLimitReached = false;

struct SpecialChronicleEntry {
  uint64_t identity = 0;
  time_t firstSeen = 0;
  time_t lastSeen = 0;
  PsramText hex;
  PsramText flight;
  PsramText type;
  PsramText typeDescription;
  PsramText specialType;
  PsramText squawk;
  PsramText routeCodes;
  PsramText selectionReason;
  float minimumDistanceKm = NAN;
  float minimumCpaKm = NAN;
  bool displayed = false;
};

constexpr size_t SPECIAL_CHRONICLE_LIMIT = 64;
PsramTable<SpecialChronicleEntry, SPECIAL_CHRONICLE_LIMIT> specialChronicle;
size_t specialChronicleCount = 0;
bool specialChronicleLimitReached = false;

bool statisticsTablesReady() {
  return seenAircraft.available() && seenSpecialAircraft.available() &&
      dailyJournal.available() && specialChronicle.available();
}

size_t statisticsTableBytes() {
  return seenAircraft.allocatedBytes() + seenSpecialAircraft.allocatedBytes() +
      dailyJournal.allocatedBytes() + specialChronicle.allocatedBytes();
}

uint32_t statisticsTableFailures() {
  return seenAircraft.allocationFailures() + seenSpecialAircraft.allocationFailures() +
      dailyJournal.allocationFailures() + specialChronicle.allocationFailures();
}

bool initializeStatisticsTables() {
  if (statisticsTablesReady()) return true;
  if (seenAircraft.allocate() && seenSpecialAircraft.allocate() &&
      dailyJournal.allocate() && specialChronicle.allocate()) return true;
  // All-or-nothing startup. Counts remain zero; readers/exporters stay safe.
  specialChronicle.release(); dailyJournal.release();
  seenSpecialAircraft.release(); seenAircraft.release();
  return false;
}

String customPageText;
uint8_t customScrollSpeed = 1;
uint8_t radarSweepIntervalSeconds = DEFAULT_RADAR_SWEEP_INTERVAL_SECONDS;
std::atomic<uint8_t> matrixIdleRadar{RadarIdle::Lower};
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
std::atomic<uint8_t> matrixRadarLabels{IdleRadarLabels::Footer};
#endif
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32
std::atomic<bool> radarIdleEnabled{true};
#endif
#if FLIGHTWALL_HAS_MATRIX
std::atomic<bool> matrixSimplePages{false};
SimpleMatrixPages::Cycle simplePageCycle;
#endif
std::atomic<uint8_t> matrixLargeLayout{LargeMatrixLayout::Full};
bool largeRadarPhase = false;
bool largeFullPagesEnabled() {
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  return matrixLargeLayout.load(std::memory_order_relaxed) == LargeMatrixLayout::Full;
#else
  return false;
#endif
}
std::atomic<bool> radarSweepLine{false};
std::atomic<uint16_t> radarSweepDurationMs{RadarSweep::PeriodMs};
bool pageEnabled[] = {true, true, true, true, true, true, true, true};
uint8_t pageOrder[] = {0, 1, 2, 3, 4, 5, 6, 7};
uint32_t pageDurationMs[] = {
    DEFAULT_PAGE_INTERVAL_MS, DEFAULT_PAGE_INTERVAL_MS,
    DEFAULT_PAGE_INTERVAL_MS, DEFAULT_PAGE_INTERVAL_MS,
    DEFAULT_PAGE_INTERVAL_MS, DEFAULT_PAGE_INTERVAL_MS,
    DEFAULT_PAGE_INTERVAL_MS, DEFAULT_PAGE_INTERVAL_MS};
bool smoothTransitions = true;
uint8_t currentPageSlot = 0;
uint32_t currentPageStarted = 0;
uint32_t radarSweepStarted = 0;
uint32_t radarSweepLastDraw = 0;
int8_t activeRenderedPage = -1;
uint32_t transitionStarted = 0;
uint8_t transitionPercent = 100;
enum class TransitionPhase { Normal, FadeOut, FadeIn };
TransitionPhase transitionPhase = TransitionPhase::Normal;
bool emergencyPagePending = false;
String displayedEmergencyKey;
uint32_t matrixRefreshHz = 0;
uint32_t matrixShowCount = 0;
uint32_t matrixShowMaxUs = 0;
uint32_t matrixShowLastUs = 0;

constexpr uint8_t BUTTON_EVENT_UP = 0x01;
constexpr uint8_t BUTTON_EVENT_DOWN = 0x02;

uint16_t red;
uint16_t blue;
uint16_t white;
uint16_t green;
uint16_t yellow;
uint16_t orange;
uint16_t cyan;
uint16_t violet;
uint16_t idlePixel;
uint16_t idleErrorPixel;

enum class VerticalState { Unknown, Climbing, Level, Descending };
enum class LookRange { Unknown, Above, Near, Far };
enum class LookDirection {
  Unknown, Above, AboveFront, AboveRight, AboveBack, AboveLeft,
  Front, Right, RightShoulder, Back, LeftShoulder, Left,
  FarFront, FarRight, FarBack, FarLeft
};

LookRange lastLookRange = LookRange::Unknown;
bool lastDirectlyAbove = false;
String lastLookFlight;

constexpr uint8_t ARROW_UP[7] = {
    0b0001000, 0b0011100, 0b0111110, 0b0001000,
    0b0001000, 0b0001000, 0b0001000};
constexpr uint8_t ARROW_UP_RIGHT[7] = {
    0b0001111, 0b0000111, 0b0001111, 0b0011101,
    0b0111000, 0b1110000, 0b1100000};
constexpr uint8_t ARROW_RIGHT[7] = {
    0b0001000, 0b0001100, 0b1111110, 0b1111111,
    0b1111110, 0b0001100, 0b0001000};
constexpr uint8_t ARROW_DOWN_RIGHT[7] = {
    0b1100000, 0b1110000, 0b0111000, 0b0011101,
    0b0001111, 0b0000111, 0b0001111};
constexpr uint8_t ARROW_DOWN[7] = {
    0b0001000, 0b0001000, 0b0001000, 0b0001000,
    0b0111110, 0b0011100, 0b0001000};
constexpr uint8_t ARROW_DOWN_LEFT[7] = {
    0b0000011, 0b0000111, 0b0001110, 0b1011100,
    0b1111000, 0b1110000, 0b1111000};
constexpr uint8_t ARROW_LEFT[7] = {
    0b0001000, 0b0011000, 0b0111111, 0b1111111,
    0b0111111, 0b0011000, 0b0001000};
constexpr uint8_t ARROW_UP_LEFT[7] = {
    0b1111000, 0b1110000, 0b1111000, 0b1011100,
    0b0001110, 0b0000111, 0b0000011};
constexpr uint8_t ABOVE_MARKER[7] = {
    0b0011100, 0b0100010, 0b1000001, 0b1001001,
    0b1000001, 0b0100010, 0b0011100};
// Uniform, equally weighted arrows used exclusively for viewing directions.
constexpr uint8_t LOOK_ARROW_UP[7] = {
    0b0001000, 0b0011100, 0b0111110, 0b1111111,
    0b0011100, 0b0011100, 0b0011100};
constexpr uint8_t LOOK_ARROW_RIGHT[7] = {
    0b0001000, 0b0001100, 0b1111110, 0b1111111,
    0b1111110, 0b0001100, 0b0001000};
constexpr uint8_t LOOK_ARROW_DOWN[7] = {
    0b0011100, 0b0011100, 0b0011100, 0b1111111,
    0b0111110, 0b0011100, 0b0001000};
constexpr uint8_t LOOK_ARROW_LEFT[7] = {
    0b0001000, 0b0011000, 0b0111111, 0b1111111,
    0b0111111, 0b0011000, 0b0001000};
constexpr uint8_t ALTITUDE_TRIANGLE_UP[7] = {
    0b0001000, 0b0011100, 0b0011100, 0b0111110,
    0b0111110, 0b1111111, 0b1111111};
constexpr uint8_t ALTITUDE_TRIANGLE_DOWN[7] = {
    0b1111111, 0b1111111, 0b0111110, 0b0111110,
    0b0011100, 0b0011100, 0b0001000};


bool quietHoursAreActive();
#if FLIGHTWALL_HAS_MATRIX
bool quietMatrixDimming() {
  return quietMatrixDim.load(std::memory_order_relaxed) && quietHoursAreActive();
}
#endif

uint8_t scaledChannel(uint8_t value) {
  return static_cast<uint32_t>(value) * BRIGHTNESS_LEVELS[brightnessIndex] *
         transitionPercent / 10000;
}


void updateColors() {
  red = matrix.color565(scaledChannel(255), 0, 0);
  blue = matrix.color565(0, scaledChannel(255), scaledChannel(255));
  white = matrix.color565(
      scaledChannel(255), scaledChannel(255), scaledChannel(255));
  green = matrix.color565(0, scaledChannel(255), 0);
  yellow = matrix.color565(scaledChannel(255), scaledChannel(220), 0);
  orange = matrix.color565(scaledChannel(255), scaledChannel(170), 0);
  cyan = matrix.color565(0, scaledChannel(255), scaledChannel(255));
  violet = matrix.color565(scaledChannel(180), 0, scaledChannel(255));
  // Fixed first reliably visible 3-bit level, independent of automatic
  // brightness. Lower values are rounded down to black by Protomatter.
  idlePixel = matrix.color565(36, 36, 36);
  idleErrorPixel = matrix.color565(36, 0, 0);
}


void showMatrix() {
  const uint32_t started = micros();
  // Clear excluded physical columns on every frame, including fills/tests/transitions.
  const int16_t width = matrixLayoutWidth();
  if (width < MATRIX_WIDTH) matrix.fillRect(width, 0, MATRIX_WIDTH - width, matrix.height(), 0);
#if FLIGHTWALL_HAS_MATRIX
  const bool rotated = matrixEffectiveRotation180.load(std::memory_order_relaxed);
  uint16_t *pixels = matrix.getBuffer();
  if (pixels && quietMatrixDimming()) {
    // Limit the final frame as some animations supply their own RGB565 colors.
    constexpr uint8_t level = 255 * BRIGHTNESS_LEVELS[0] / 100;
    const uint16_t limit = matrix.color565(level, level, level);
    for (int y = 0; y < matrix.height(); ++y)
      for (int x = 0; x < width; ++x) {
        uint16_t &pixel = pixels[y * MATRIX_WIDTH + x];
        pixel = QuietMatrix::limitPixel(pixel, limit);
      }
  }
  if (rotated) MatrixOrientation::rotate180(pixels, MATRIX_WIDTH, width, matrix.height());
#endif
  // Protomatter synchronously converts the RGB565 canvas into separate DMA planes.
  matrix.show();
#if FLIGHTWALL_HAS_MATRIX
  if (rotated) MatrixOrientation::rotate180(pixels, MATRIX_WIDTH, width, matrix.height());
#endif
  matrixShowLastUs = micros() - started;
  matrixShowMaxUs = max(matrixShowMaxUs, matrixShowLastUs);
  ++matrixShowCount;
}


void setTransitionPercent(uint8_t percent) {
  percent = min<uint8_t>(percent, 100);
  if (percent == transitionPercent) return;
  transitionPercent = percent;
  updateColors();
}


String displayAscii(String text) {
  text.replace("Ä", "AE");
  text.replace("Ö", "OE");
  text.replace("Ü", "UE");
  text.replace("ä", "ae");
  text.replace("ö", "oe");
  text.replace("ü", "ue");
  text.replace("ß", "SS");
  text.replace("é", "e");
  text.replace("è", "e");
  text.replace("ê", "e");
  text.replace("É", "E");
  text.replace("È", "E");
  text.replace("Ê", "E");
  text.replace("á", "a");
  text.replace("à", "a");
  text.replace("â", "a");
  text.replace("ā", "a");
  text.replace("ă", "a");
  text.replace("Á", "A");
  text.replace("À", "A");
  text.replace("Â", "A");
  text.replace("Ā", "A");
  text.replace("Ă", "A");
  text.replace("ó", "o");
  text.replace("ò", "o");
  text.replace("Ó", "O");
  text.replace("Ò", "O");
  text.replace("ú", "u");
  text.replace("ù", "u");
  text.replace("Ú", "U");
  text.replace("Ù", "U");
  text.replace("ç", "c");
  text.replace("Ç", "C");
  text.replace("š", "s");
  text.replace("Š", "S");
  text.replace("ş", "s");
  text.replace("Ş", "S");

  String ascii;
  ascii.reserve(text.length());
  for (size_t index = 0; index < text.length(); ++index) {
    const uint8_t character = static_cast<uint8_t>(text[index]);
    if (character >= 32 && character <= 126) ascii += static_cast<char>(character);
  }
  return ascii;
}


String clipped(String text, size_t maximumLength) {
  text = displayAscii(text);
  text.trim();
  if (text.length() > maximumLength) {
    text.remove(maximumLength);
  }
  return text;
}


int jsonValueStart(const String &json, const char *key) {
  const String token = "\"" + String(key) + "\"";
  int position = json.indexOf(token);
  if (position < 0) return -1;
  position = json.indexOf(':', position + token.length());
  if (position < 0) return -1;
  do {
    ++position;
  } while (position < static_cast<int>(json.length()) &&
           (json[position] == ' ' || json[position] == '\r' ||
            json[position] == '\n' || json[position] == '\t'));
  return position;
}


String jsonString(const String &json, const char *key) {
  int position = jsonValueStart(json, key);
  if (position < 0 || json[position] != '"') return "";
  String result;
  for (++position; position < static_cast<int>(json.length()); ++position) {
    const char character = json[position];
    if (character == '"') break;
    if (character == '\\' && position + 1 < static_cast<int>(json.length())) {
      const char escaped = json[++position];
      if (escaped == 'n') result += ' ';
      else if (escaped == 't') result += ' ';
      else if (escaped == 'u') {
        position += 4;
        result += '?';
      } else result += escaped;
    } else {
      result += character;
    }
  }
  return result;
}


float jsonNumber(const String &json, const char *key) {
  const int position = jsonValueStart(json, key);
  if (position < 0 || json.startsWith("null", position)) return NAN;
  return json.substring(position).toFloat();
}


bool jsonBoolean(const String &json, const char *key) {
  const int position = jsonValueStart(json, key);
  return position >= 0 && json.startsWith("true", position);
}


String jsonFirstArrayString(const String &json, const char *key) {
  int position = jsonValueStart(json, key);
  if (position < 0 || json[position] != '[') return "";
  const int arrayEnd = json.indexOf(']', position + 1);
  if (arrayEnd < 0) return "";
  position = json.indexOf('"', position + 1);
  if (position < 0 || position > arrayEnd) return "";
  const int end = json.indexOf('"', position + 1);
  if (end < 0 || end > arrayEnd) return "";
  return json.substring(position + 1, end);
}


void drawLine(int16_t x, int16_t y, const String &text, uint16_t color,
              uint8_t size = 1) {
  matrix.setFont(nullptr);
  matrix.setTextSize(size);
  matrix.setTextWrap(false);
  matrix.setTextColor(color);
  matrix.setCursor(x, y);
  matrix.print(text);
}


uint16_t aircraftColor() {
  String category = flight.specialType;
  category.toUpperCase();
  if (category.indexOf("POLICE") >= 0 || category.indexOf("POLIZEI") >= 0) return cyan;
  if (category.indexOf("MILIT") >= 0 ||
      category.indexOf("AIRFORCE") >= 0) return red;
  if (category.indexOf("HELICOPTER") >= 0 || category.indexOf("HUBSCHRAUBER") >= 0) return yellow;
  if (category.indexOf("A380") >= 0) return violet;
  if (category.indexOf("GOVERNMENT") >= 0 || category.indexOf("REGIERUNG") >= 0) return blue;
  return red;
}


enum class CompactIconKind : uint8_t {
  Helicopter,
  A380,
  Military,
  Police,
  Government,
  Ship,
  Generic
};


CompactIconKind compactIconKind(const String &specialType) {
  String category = specialType;
  category.toUpperCase();
  if (category.indexOf("HELICOPTER") >= 0 ||
      category.indexOf("HUBSCHRAUBER") >= 0) {
    return CompactIconKind::Helicopter;
  }
  if (category.indexOf("A380") >= 0) return CompactIconKind::A380;
  if (category.indexOf("MILIT") >= 0 ||
      category.indexOf("AIRFORCE") >= 0) return CompactIconKind::Military;
  if (category.indexOf("POLICE") >= 0 ||
      category.indexOf("POLIZEI") >= 0) {
    return CompactIconKind::Police;
  }
  if (category.indexOf("GOVERNMENT") >= 0 ||
      category.indexOf("REGIERUNG") >= 0) {
    return CompactIconKind::Government;
  }
  if (category.indexOf("SHIP") >= 0 ||
      category.indexOf("LUFTSCHIFF") >= 0) {
    return CompactIconKind::Ship;
  }
  return CompactIconKind::Generic;
}


constexpr uint16_t COMPACT_ICON_HELICOPTER[7] = {
    0b00000011000000, 0b00111111111100, 0b00000011000000,
    0b00001111110000, 0b00011111111000, 0b00000111100000,
    0b00001000010000};
constexpr uint16_t COMPACT_ICON_A380[7] = {
    0b00000011000000, 0b00000111100000, 0b11000111100011,
    0b01111111111110, 0b00001111110000, 0b00000111100000,
    0b00000011000000};
constexpr uint16_t COMPACT_ICON_MILITARY[7] = {
    0b00000011000000, 0b00000111100000, 0b00011111111000,
    0b11111111111111, 0b00001111110000, 0b00000111100000,
    0b00001000010000};
constexpr uint16_t COMPACT_ICON_POLICE[7] = {
    0b00011111111000, 0b00110000001100, 0b01100011000110,
    0b01100111100110, 0b01100011000110, 0b00110000001100,
    0b00011111111000};
constexpr uint16_t COMPACT_ICON_GOVERNMENT[7] = {
    0b00000111100000, 0b00001111110000, 0b00011111111000,
    0b00111111111100, 0b00011011011000, 0b00011011011000,
    0b00111111111100};
constexpr uint16_t COMPACT_ICON_SHIP[7] = {
    0b00011111111000, 0b01111111111110, 0b11111111111111,
    0b01111111111110, 0b00011111111000, 0b00000111100000,
    0b00001111110000};
constexpr uint16_t COMPACT_ICON_GENERIC[7] = {
    0b00000011000000, 0b00000111100000, 0b00110011001100,
    0b00011111111000, 0b00001111110000, 0b00000111100000,
    0b00000011000000};


const uint16_t *compactIconBitmap(CompactIconKind kind) {
  switch (kind) {
    case CompactIconKind::Helicopter: return COMPACT_ICON_HELICOPTER;
    case CompactIconKind::A380: return COMPACT_ICON_A380;
    case CompactIconKind::Military: return COMPACT_ICON_MILITARY;
    case CompactIconKind::Police: return COMPACT_ICON_POLICE;
    case CompactIconKind::Government: return COMPACT_ICON_GOVERNMENT;
    case CompactIconKind::Ship: return COMPACT_ICON_SHIP;
    default: return COMPACT_ICON_GENERIC;
  }
}


uint16_t compactIconColor(CompactIconKind kind) {
  switch (kind) {
    case CompactIconKind::Helicopter: return yellow;
    case CompactIconKind::A380: return violet;
    case CompactIconKind::Military: return red;
    case CompactIconKind::Police: return cyan;
    case CompactIconKind::Government: return blue;
    case CompactIconKind::Ship: return red;
    default: return red;
  }
}


void drawCompactSpecialIcon(CompactIconKind kind, int16_t x, int16_t y,
                            uint16_t color) {
  const uint16_t *bitmap = compactIconBitmap(kind);
  for (uint8_t row = 0; row < 7; ++row) {
    for (uint8_t column = 0; column < 14; ++column) {
      if (bitmap[row] & (1U << (13 - column))) {
        matrix.drawPixel(x + column, y + row, color);
      }
    }
  }
}


void drawCurrentSpecialIcon(int16_t x, int16_t y = 0) {
  if (!flight.specialType.length()) return;
  const CompactIconKind kind = compactIconKind(flight.specialType);
  drawCompactSpecialIcon(kind, x, y, compactIconColor(kind));
}


void drawHeader() {
  String callsign = clipped(flight.flight.length() ? flight.flight : "UNBEKANNT", 8);
  const String aircraftType = clipped(flight.type, 4);
  const int16_t typeX = matrixLayoutWidth() - aircraftType.length() * 6;
  const bool hasSpecial = flight.specialType.length();
  const int16_t iconX = typeX - 16;
  drawLine(0, 0, callsign, aircraftColor(),
           callsign.length() <= (hasSpecial ? 7 : 8) ? 2 : 1);
  if (hasSpecial) drawCurrentSpecialIcon(iconX);
  drawLine(typeX, 0, aircraftType, white);
}


void drawArrowBitmap(int16_t x, int16_t y, const uint8_t bitmap[7],
                     uint16_t color) {
  for (uint8_t row = 0; row < 7; ++row) {
    for (uint8_t column = 0; column < 7; ++column) {
      if (bitmap[row] & (1 << (6 - column))) {
        matrix.drawPixel(x + column, y + row, color);
      }
    }
  }
}


VerticalState verticalState() {
  String motion = flight.verticalMotion;
  motion.toUpperCase();
  if (motion.startsWith("STEIG")) return VerticalState::Climbing;
  if (motion.startsWith("SINK")) return VerticalState::Descending;
  if (motion.startsWith("HAELT") || motion.startsWith("HALT")) {
    return VerticalState::Level;
  }
  if (!isnan(flight.verticalRateFpm)) {
    if (flight.verticalRateFpm > 64) return VerticalState::Climbing;
    if (flight.verticalRateFpm < -64) return VerticalState::Descending;
    return VerticalState::Level;
  }
  return VerticalState::Unknown;
}


void drawAltitudeArrowAt(int16_t x, int16_t y) {
  switch (verticalState()) {
    case VerticalState::Climbing:
      drawArrowBitmap(x, y, ARROW_UP_RIGHT, green);
      break;
    case VerticalState::Descending:
      drawArrowBitmap(x, y, ARROW_DOWN_RIGHT, orange);
      break;
    case VerticalState::Level:
      drawArrowBitmap(x, y, ARROW_RIGHT, white);
      break;
    default:
      break;
  }
}


void drawCompactAltitudeIndicatorAt(int16_t x, int16_t y) {
  switch (verticalState()) {
    case VerticalState::Climbing:
      drawArrowBitmap(x, y, ALTITUDE_TRIANGLE_UP, green);
      break;
    case VerticalState::Descending:
      drawArrowBitmap(x, y, ALTITUDE_TRIANGLE_DOWN, orange);
      break;
    default:
      break;
  }
}


float zenithAngleDegrees() {
  if (isnan(flight.altitudeFt) || isnan(flight.distanceKm)) return NAN;
  const float relativeHeightKm =
      (flight.altitudeFt * 0.3048f - observerElevationM) / 1000.0f;
  if (relativeHeightKm <= 0.0f) return 90.0f;
  return atan2f(max(0.0f, flight.distanceKm), relativeHeightKm) *
         180.0f / PI;
}


float elevationAngleDegrees() {
  const float zenith = zenithAngleDegrees();
  return isnan(zenith) ? NAN : 90.0f - zenith;
}


LookRange currentLookRange() {
  if (lastLookFlight != flight.flight) {
    lastLookFlight = flight.flight;
    lastLookRange = LookRange::Unknown;
    lastDirectlyAbove = false;
  }

  const float zenith = zenithAngleDegrees();
  if (!isnan(zenith)) {
    const float aboveLimit = ABOVE_ZENITH_DEG +
        (lastLookRange == LookRange::Above ? ZENITH_HYSTERESIS_DEG : 0.0f);
    if (zenith <= aboveLimit) {
      lastLookRange = LookRange::Above;
      const float directLimit = DIRECTLY_ABOVE_ZENITH_DEG +
          (lastDirectlyAbove ? ZENITH_HYSTERESIS_DEG : 0.0f);
      lastDirectlyAbove = zenith <= directLimit;
      return lastLookRange;
    }
  }
  lastDirectlyAbove = false;

  const float elevation = elevationAngleDegrees();
  if (!isnan(elevation)) {
    const float farLimit = farDirectionElevationDeg +
        (lastLookRange == LookRange::Far ? ZENITH_HYSTERESIS_DEG : 0.0f);
    if (elevation <= farLimit) {
      lastLookRange = LookRange::Far;
      return lastLookRange;
    }
  }
  lastLookRange = LookRange::Near;
  return lastLookRange;
}


LookDirection lookDirection(float angle) {
  if (isnan(angle)) return LookDirection::Unknown;
  const float absolute = fabs(angle);
  const LookRange range = currentLookRange();
  if (range == LookRange::Above) {
    if (lastDirectlyAbove) return LookDirection::Above;
    if (absolute <= 45) return LookDirection::AboveFront;
    if (absolute >= 135) return LookDirection::AboveBack;
    return angle > 0 ? LookDirection::AboveRight : LookDirection::AboveLeft;
  }
  if (range == LookRange::Far) {
    if (absolute <= 45) return LookDirection::FarFront;
    if (absolute >= 135) return LookDirection::FarBack;
    return angle > 0 ? LookDirection::FarRight : LookDirection::FarLeft;
  }
  if (absolute <= 30) return LookDirection::Front;
  if (absolute <= 100) return angle > 0 ? LookDirection::Right : LookDirection::Left;
  if (absolute <= 150) {
    return angle > 0 ? LookDirection::RightShoulder : LookDirection::LeftShoulder;
  }
  return LookDirection::Back;
}


String compactLookDirection(float angle) {
  switch (lookDirection(angle)) {
    case LookDirection::Above: return uiText("oben", "above");
    case LookDirection::AboveFront: return uiText("oben vorne", "above front");
    case LookDirection::AboveRight: return uiText("oben rechts", "above right");
    case LookDirection::AboveBack: return uiText("oben hinten", "above rear");
    case LookDirection::AboveLeft: return uiText("oben links", "above left");
    case LookDirection::Front: return uiText("vorne", "front");
    case LookDirection::Right: return uiText("rechts", "right");
    case LookDirection::RightShoulder: return uiText("rechte Schulter", "right rear");
    case LookDirection::Back: return uiText("hinten", "rear");
    case LookDirection::LeftShoulder: return uiText("linke Schulter", "left rear");
    case LookDirection::Left: return uiText("links", "left");
    case LookDirection::FarFront: return uiText("weit vorne", "far front");
    case LookDirection::FarRight: return uiText("weit rechts", "far right");
    case LookDirection::FarBack: return uiText("weit hinten", "far rear");
    case LookDirection::FarLeft: return uiText("weit links", "far left");
    default: return uiText("richtung ?", "direction ?");
  }
}


void drawLookArrowAt(float angle, int16_t x, int16_t y, uint16_t color) {
  const LookDirection direction = lookDirection(angle);
  const uint8_t *bitmap = nullptr;
  switch (direction) {
    case LookDirection::Above: bitmap = ABOVE_MARKER; break;
    case LookDirection::AboveFront:
    case LookDirection::Front:
    case LookDirection::FarFront: bitmap = LOOK_ARROW_UP; break;
    case LookDirection::AboveRight: bitmap = ARROW_UP_RIGHT; break;
    case LookDirection::Right:
    case LookDirection::FarRight: bitmap = LOOK_ARROW_RIGHT; break;
    case LookDirection::RightShoulder: bitmap = ARROW_DOWN_RIGHT; break;
    case LookDirection::AboveBack:
    case LookDirection::Back:
    case LookDirection::FarBack: bitmap = LOOK_ARROW_DOWN; break;
    case LookDirection::LeftShoulder: bitmap = ARROW_DOWN_LEFT; break;
    case LookDirection::AboveLeft: bitmap = ARROW_UP_LEFT; break;
    case LookDirection::Left:
    case LookDirection::FarLeft: bitmap = LOOK_ARROW_LEFT; break;
    default: break;
  }
  if (bitmap != nullptr) drawArrowBitmap(x, y, bitmap, color);
}


String localizedCompassToken(String direction) {
  if (!uiEnglish) direction.replace("E", "O");
  return direction;
}


void drawMainPage() {
  drawHeader();

  String metrics;
  if (!isnan(flight.distanceKm)) metrics += String(flight.distanceKm, 1) + "km ";
  metrics += clipped(localizedCompassToken(flight.direction), 2);
  if (flight.onGround) {
    metrics += " ";
    metrics += uiText(flight.verticalMotion == "rollt" ? "rollt" :
                          flight.verticalMotion == "steht" ? "steht" :
                          "am Boden",
                      flight.verticalMotion == "rollt" ? "taxiing" :
                          flight.verticalMotion == "steht" ? "standing" :
                          "on ground");
  } else if (!isnan(flight.altitudeFt)) {
    metrics += " " + String(static_cast<int>(round(flight.altitudeFt))) + "ft";
  }
  const String shownMetrics = clipped(metrics, 19);
  drawLine(0, 16, shownMetrics, white);
  drawCompactAltitudeIndicatorAt(matrixLayoutWidth() - 7, 16);

  drawLookArrowAt(flight.relativeBearing, 0, 24, yellow);
  drawLine(10, 24, compactLookDirection(flight.relativeBearing), yellow);
}


bool flightHasClosedLoopRoute() {
  String codes = flight.routeCodes;
  codes.trim();
  const int firstSeparator = codes.indexOf('-');
  const int lastSeparator = codes.lastIndexOf('-');
  if (firstSeparator <= 0 || lastSeparator <= firstSeparator ||
      lastSeparator >= static_cast<int>(codes.length()) - 1) {
    return false;
  }

  String first = codes.substring(0, firstSeparator);
  String last = codes.substring(lastSeparator + 1);
  first.trim();
  last.trim();
  first.toUpperCase();
  last.toUpperCase();
  return first.length() && first == last;
}


String compactLoopRouteCodes() {
  String route = flight.routeCodes;
  if (flightHasClosedLoopRoute()) {
    route.remove(route.lastIndexOf('-'));
    route.replace("-", "<>");
  } else {
    route.replace("-", ">");
  }
  return route;
}


String compactLoopRouteNames() {
  String names = displayAscii(flight.routeNames);
  if (names.isEmpty()) return compactLoopRouteCodes();
  if (!flightHasClosedLoopRoute()) return names;

  const int finalSeparator = names.lastIndexOf(" > ");
  if (finalSeparator > 0) names.remove(finalSeparator);
  names.replace(" > ", " <> ");
  return names;
}


String compactRoute() {
  if (flight.routeCodes.length()) {
    return clipped(compactLoopRouteCodes(), 21);
  }
  const String origin = clipped(flight.origin, 4);
  const String destination = clipped(flight.destination, 4);
  if (origin.length() && destination.length()) return origin + ">" + destination;
  if (origin.length()) return origin;
  return destination;
}


String displayedAirline() {
  String airline = flight.airline;
  airline.trim();
  String comparison = airline;
  comparison.toUpperCase();
  return comparison == "UNKNOWN" ? uiText("Airline unbekannt", "Airline N/A") : airline;
}


void drawRoutePage() {
  drawHeader();
  drawLine(0, 16, clipped(displayedAirline(), 21), blue);

  String route = compactRoute();
  if (!isnan(flight.speedKmh)) {
    if (route.length()) route += " ";
    route += String(static_cast<int>(round(flight.speedKmh))) + "km/h";
  }
  drawLine(0, 24, clipped(route, 21), white);
}


uint32_t airportScrollDuration(const String &text, int16_t regionWidth);
int16_t airportTextX(const String &text, int16_t regionWidth, uint32_t elapsedMs);

uint32_t scrollingTextDuration(const String &text);
int16_t scrollingTextX(const String &text, uint32_t elapsedMs);


String cpaPageDetails() {
  String details = flight.specialType;
  String description = flight.typeDescription;
  description.trim();
  if (!description.length()) description = flight.type;
  if (description.length()) {
    if (details.length()) details += " | ";
    details += description;
  }
  return displayAscii(details);
}


void drawCpaPage() {
  drawHeader();
  String cpa = "CPA ";
  cpa += isnan(flight.cpaKm) ? "?" : String(flight.cpaKm, 1) + "km";
  const bool departing = flight.motion == "departing";
  if (departing) {
    const String departingText = uiText("entfernt sich", "departing");
    if (cpa.length() + 1 + departingText.length() <= 21) {
      cpa += " " + departingText;
    } else {
      cpa += uiText(" geht", " away");
    }
  } else if (!isnan(flight.cpaMinutes)) {
    const String countdown = cpaCountdownText(flight);
    cpa += " in " + (countdown.length()
                         ? countdown
                         : String(static_cast<int>(round(flight.cpaMinutes))) + "min");
  }
  drawLine(0, 16, clipped(cpa, 21), departing ? orange : green);

  const String details = cpaPageDetails();
  const uint32_t elapsed = millis() - currentPageStarted;
  drawLine(airportTextX(details, matrixLayoutWidth(), elapsed), 24, details, aircraftColor());
}


uint32_t cpaPageDuration() {
  return airportScrollDuration(cpaPageDetails(), matrixLayoutWidth());
}


String compactAircraftType() {
  return clipped(flight.type.length() ? flight.type : "Typ ?", 8);
}


int16_t compactHeaderLeftRegionWidth() {
  const int16_t typeX = matrixLayoutWidth() - compactAircraftType().length() * 6;
  return typeX - (flight.specialType.length() ? 18 : 2);
}


void drawCompactTypeHeader() {
  const String aircraftType = clipped(
      flight.type.length() ? flight.type : "Typ ?", 8);
  const int16_t typeX = matrixLayoutWidth() - aircraftType.length() * 6;
  if (flight.specialType.length()) {
    const CompactIconKind kind = compactIconKind(flight.specialType);
    drawCompactSpecialIcon(kind, typeX - 16, 0, compactIconColor(kind));
  }
  drawLine(typeX, 0, aircraftType, white);
}


void drawCompactDetails() {
  const String distance = isnan(flight.distanceKm) ?
      "?km" : String(flight.distanceKm, 1) + "km";
  const String altitude = flight.onGround
      ? uiText(flight.verticalMotion == "rollt" ? "rollt" :
                   flight.verticalMotion == "steht" ? "steht" : "Boden",
               flight.verticalMotion == "rollt" ? "taxi" :
                   flight.verticalMotion == "steht" ? "stand" : "ground")
      : (isnan(flight.altitudeFt)
             ? "?ft"
             : String(static_cast<int>(round(flight.altitudeFt))) + "ft");
  const String metrics = distance + " " + altitude;
  drawLine(0, 8, metrics, yellow);
  const int16_t indicatorX = metrics.length() * 6 + 1;
  const VerticalState state = verticalState();
  const bool hasIndicator = state == VerticalState::Climbing ||
      state == VerticalState::Descending;
  const int16_t tightSpeedX = metrics.length() * 6 + 1;
  int16_t preferredSpeedX = metrics.length() * 6 + 6;
  if (hasIndicator && indicatorX + 7 <= matrixLayoutWidth()) {
    drawCompactAltitudeIndicatorAt(indicatorX, 8);
    preferredSpeedX = indicatorX + 8;
  }

  if (!isnan(flight.speedKmh)) {
    const String speedValue = String(static_cast<int>(round(flight.speedKmh)));
    const String fullSpeed = speedValue + "kmh";
    const String shortSpeed = speedValue + "k";
    const int16_t fullWidth = fullSpeed.length() * 6 - 1;
    const int16_t shortWidth = shortSpeed.length() * 6 - 1;
    if (preferredSpeedX + fullWidth <= matrixLayoutWidth()) {
      drawLine(preferredSpeedX, 8, fullSpeed, yellow);
    } else if (preferredSpeedX + shortWidth <= matrixLayoutWidth()) {
      drawLine(preferredSpeedX, 8, shortSpeed, yellow);
    } else if (!hasIndicator && tightSpeedX + fullWidth <= matrixLayoutWidth()) {
      drawLine(tightSpeedX, 8, fullSpeed, yellow);
    } else if (!hasIndicator && tightSpeedX + shortWidth <= matrixLayoutWidth()) {
      drawLine(tightSpeedX, 8, shortSpeed, yellow);
    }
  }

  const int absoluteBearing = isnan(flight.bearing)
      ? -1 : static_cast<int>(round(flight.bearing)) % 360;
  const String bearingText = absoluteBearing < 0
      ? "?" : String(absoluteBearing);
  const int16_t degreeX = matrixLayoutWidth() - 14;
  const int16_t bearingX = degreeX - 1 - bearingText.length() * 6;
  const uint8_t lookTextLength = static_cast<uint8_t>(max(1, bearingX / 6));
  drawLine(0, 16,
           clipped(compactLookDirection(flight.relativeBearing), lookTextLength),
           cyan);
  drawLine(bearingX, 16, bearingText, cyan);
  matrix.drawCircle(degreeX + 1, 18, 1, cyan);
  drawLookArrowAt(flight.relativeBearing, matrixLayoutWidth() - 7, 16, yellow);
}


void drawCompactTop() {
  const String flightNumber = clipped(
      flight.flight.length() ? flight.flight : uiText("Flug ?", "Flight ?"), 10);
  drawLine(0, 0, flightNumber, red);
  drawCompactTypeHeader();

  drawCompactDetails();
}


void drawCompactPage() {
  drawCompactTop();

  String bottom = compactRoute();
  const bool departing = flight.motion == "departing";
  String cpa;
  if (departing) {
    const uint8_t separatorLength = bottom.length() ? 1 : 0;
    const String departingText = uiText("entfernt sich", "departing");
    cpa = bottom.length() + separatorLength + departingText.length() <= 21 ?
        departingText : uiText("geht", "away");
  } else if (!isnan(flight.cpaKm)) {
    cpa = "CPA " + String(flight.cpaKm, 1);
    if (!isnan(flight.cpaMinutes)) {
      const String countdown = cpaCountdownText(flight, true);
      const String withMinutes = cpa + "/" +
          (countdown.length() ? countdown :
           String(static_cast<int>(round(flight.cpaMinutes))) + "m");
      if (bottom.length() + 1 + withMinutes.length() <= 21) cpa = withMinutes;
    }
  }
  if (cpa.length()) {
    if (bottom.length()) bottom += " ";
    bottom += cpa;
  }
  drawLine(0, 24, clipped(bottom, 21), departing ? orange : green);
}


int16_t airportHalfWidth() { return (matrixLayoutWidth() - 8) / 2; }
int16_t airportSeparatorX() { return airportHalfWidth() + 1; }
int16_t airportDestinationX() { return airportHalfWidth() + 8; }
constexpr uint32_t AIRPORT_NAMES_MINIMUM_MS = 5000;
constexpr uint32_t AIRPORT_HALF_PAUSE_MS = 800;
constexpr uint32_t AIRPORT_HALF_PIXEL_MS = 80;
constexpr uint32_t AIRPORT_RETURN_PIXEL_MS = 20;


String limitedAirportText(const String &name) {
  String text = displayAscii(name);
  text.trim();
  if (text.length() > 128) text.remove(128);
  return text;
}


String limitedAirlineText() {
  String airline = displayedAirline();
  String text = displayAscii(airline.length() ? airline : "Airline ?");
  text.trim();
  if (text.length() > 128) text.remove(128);
  return text;
}


uint32_t airportScrollDuration(const String &text, int16_t regionWidth) {
  const uint32_t textWidth = text.length() * 6UL;
  if (textWidth <= static_cast<uint32_t>(regionWidth)) return 0;
  const uint32_t travelPixels = textWidth - regionWidth;
  return AIRPORT_HALF_PAUSE_MS +
         travelPixels * AIRPORT_HALF_PIXEL_MS +
         AIRPORT_HALF_PAUSE_MS +
         travelPixels * AIRPORT_RETURN_PIXEL_MS +
         AIRPORT_HALF_PAUSE_MS;
}


uint32_t compactAirportsNamePhaseDuration() {
  if (flightHasClosedLoopRoute()) {
    return max(airportScrollDuration(
                   limitedAirportText(compactLoopRouteNames()), matrixLayoutWidth()),
               AIRPORT_NAMES_MINIMUM_MS);
  }

  const String origin = limitedAirportText(flight.originName);
  const String destination = limitedAirportText(flight.destinationName);
  const int16_t originWidth = origin.length() * 6;
  const int16_t destinationWidth = destination.length() * 6;
  uint32_t scrollDuration = 0;

  if (!origin.length()) {
    scrollDuration = airportScrollDuration(destination, matrixLayoutWidth());
  } else if (!destination.length()) {
    scrollDuration = airportScrollDuration(origin, matrixLayoutWidth());
  } else if (originWidth + 6 + destinationWidth <= matrixLayoutWidth()) {
    scrollDuration = 0;
  } else if (originWidth < matrixLayoutWidth() / 2) {
    scrollDuration = airportScrollDuration(
        destination, matrixLayoutWidth() - originWidth - 6);
  } else if (destinationWidth < matrixLayoutWidth() / 2) {
    scrollDuration = airportScrollDuration(
        origin, matrixLayoutWidth() - destinationWidth - 6);
  } else {
    scrollDuration = max(
        airportScrollDuration(origin, airportHalfWidth()),
        airportScrollDuration(destination, airportHalfWidth()));
  }
  return max(scrollDuration, AIRPORT_NAMES_MINIMUM_MS);
}


uint32_t compactAirportsMinimumDuration() {
  const uint32_t airlineDuration = airportScrollDuration(
      limitedAirlineText(), compactHeaderLeftRegionWidth());
  return max(compactAirportsNamePhaseDuration(), airlineDuration);
}


int16_t airportTextX(const String &text, int16_t regionWidth,
                     uint32_t elapsedMs) {
  const int16_t textWidth = text.length() * 6;
  if (textWidth <= regionWidth) return 0;

  const int16_t travelPixels = textWidth - regionWidth;
  const int16_t finalX = -travelPixels;
  if (elapsedMs < AIRPORT_HALF_PAUSE_MS) return 0;
  elapsedMs -= AIRPORT_HALF_PAUSE_MS;

  const uint32_t forwardMs = travelPixels * AIRPORT_HALF_PIXEL_MS;
  if (elapsedMs < forwardMs) {
    return -static_cast<int16_t>(elapsedMs / AIRPORT_HALF_PIXEL_MS);
  }
  elapsedMs -= forwardMs;
  if (elapsedMs < AIRPORT_HALF_PAUSE_MS) return finalX;
  elapsedMs -= AIRPORT_HALF_PAUSE_MS;

  const uint32_t returnMs = travelPixels * AIRPORT_RETURN_PIXEL_MS;
  if (elapsedMs < returnMs) {
    return finalX + static_cast<int16_t>(elapsedMs / AIRPORT_RETURN_PIXEL_MS);
  }
  return 0;
}


void drawAirportRegion(const String &text, int16_t regionX,
                       int16_t regionY, int16_t regionWidth,
                       int16_t textX, uint16_t color) {
  if (!text.length() || airportTextCanvas.getBuffer() == nullptr) return;
  airportTextCanvas.fillScreen(0);
  airportTextCanvas.setFont(nullptr);
  airportTextCanvas.setTextSize(1);
  airportTextCanvas.setTextWrap(false);
  airportTextCanvas.setTextColor(1);
  airportTextCanvas.setCursor(0, 0);
  airportTextCanvas.print(text);
  for (int16_t x = 0; x < regionWidth; ++x) {
    const int16_t sourceX = x - textX;
    if (sourceX < 0 || sourceX >= AIRPORT_TEXT_CANVAS_WIDTH) continue;
    for (int16_t y = 0; y < 8; ++y) {
      if (airportTextCanvas.getPixel(sourceX, y)) {
        matrix.drawPixel(regionX + x, regionY + y, color);
      }
    }
  }
}


void drawCompactAirportsPage() {
  const uint32_t elapsed = millis() - currentPageStarted;
  const String airline = limitedAirlineText();
  const int16_t airlineRegionWidth = compactHeaderLeftRegionWidth();
  drawAirportRegion(airline, 0, 0, airlineRegionWidth,
                    airportTextX(airline, airlineRegionWidth, elapsed), red);
  drawCompactTypeHeader();
  drawCompactDetails();

  if (flightHasClosedLoopRoute()) {
    const String route = limitedAirportText(compactLoopRouteNames());
    drawAirportRegion(route, 0, 24, matrixLayoutWidth(),
                      airportTextX(route, matrixLayoutWidth(), elapsed), white);
    return;
  }

  const String origin = limitedAirportText(flight.originName);
  const String destination = limitedAirportText(flight.destinationName);
  const int16_t originWidth = origin.length() * 6;
  const int16_t destinationWidth = destination.length() * 6;

  if (!origin.length()) {
    const int16_t x = destinationWidth <= matrixLayoutWidth() ?
        matrixLayoutWidth() - destinationWidth :
        airportTextX(destination, matrixLayoutWidth(), elapsed);
    drawAirportRegion(destination, 0, 24, matrixLayoutWidth(), x, yellow);
    return;
  }
  if (!destination.length()) {
    drawAirportRegion(origin, 0, 24, matrixLayoutWidth(),
                      airportTextX(origin, matrixLayoutWidth(), elapsed), white);
    return;
  }

  if (originWidth + 6 + destinationWidth <= matrixLayoutWidth()) {
    const int16_t destinationX = matrixLayoutWidth() - destinationWidth;
    const int16_t separatorX = originWidth +
        (destinationX - originWidth - 6) / 2;
    drawAirportRegion(origin, 0, 24, originWidth, 0, white);
    drawLine(separatorX, 24, ">", cyan);
    drawAirportRegion(destination, destinationX, 24, destinationWidth, 0, yellow);
  } else if (originWidth < matrixLayoutWidth() / 2) {
    const int16_t separatorX = originWidth;
    const int16_t destinationX = separatorX + 6;
    const int16_t destinationRegionWidth = matrixLayoutWidth() - destinationX;
    drawAirportRegion(origin, 0, 24, originWidth, 0, white);
    drawLine(separatorX, 24, ">", cyan);
    drawAirportRegion(destination, destinationX, 24, destinationRegionWidth,
                      airportTextX(destination, destinationRegionWidth, elapsed),
                      yellow);
  } else if (destinationWidth < matrixLayoutWidth() / 2) {
    const int16_t destinationX = matrixLayoutWidth() - destinationWidth;
    const int16_t separatorX = destinationX - 6;
    drawAirportRegion(origin, 0, 24, separatorX,
                      airportTextX(origin, separatorX, elapsed), white);
    drawLine(separatorX, 24, ">", cyan);
    drawAirportRegion(destination, destinationX, 24, destinationWidth, 0, yellow);
  } else {
    drawAirportRegion(origin, 0, 24, airportHalfWidth(),
                      airportTextX(origin, airportHalfWidth(), elapsed), white);
    drawLine(airportSeparatorX(), 24, ">", cyan);
    drawAirportRegion(destination, airportDestinationX(), 24, airportHalfWidth(),
                      airportTextX(destination, airportHalfWidth(), elapsed),
                      yellow);
  }
}


constexpr uint32_t SCROLL_PAUSE_MS = 1500;
constexpr uint32_t SCROLL_PIXEL_MS = 80;


uint32_t scrollingTextDuration(const String &text) {
  const int16_t textWidth = text.length() * 6;
  if (textWidth <= matrixLayoutWidth()) return 0;
  return SCROLL_PAUSE_MS +
         (textWidth - matrixLayoutWidth()) * SCROLL_PIXEL_MS +
         SCROLL_PAUSE_MS;
}


int16_t scrollingTextX(const String &text, uint32_t elapsedMs) {
  const int16_t textWidth = text.length() * 6;
  if (textWidth <= matrixLayoutWidth() || elapsedMs < SCROLL_PAUSE_MS) return 0;
  const uint32_t travelMs = (textWidth - matrixLayoutWidth()) * SCROLL_PIXEL_MS;
  if (elapsedMs < SCROLL_PAUSE_MS + travelMs) {
    return -static_cast<int16_t>(
        (elapsedMs - SCROLL_PAUSE_MS) / SCROLL_PIXEL_MS);
  }
  return matrixLayoutWidth() - textWidth;
}


#if FLIGHTWALL_HAS_MATRIX
// Fit a complete long line into the fixed six-second information window.
int16_t bootTextX(const String &text, uint32_t elapsedMs) {
  const int16_t travel = static_cast<int16_t>(text.length() * 6) - matrixLayoutWidth();
  if (travel <= 0 || elapsedMs <= 500) return 0;
  const uint32_t progress = min<uint32_t>(elapsedMs - 500, 5000);
  return -static_cast<int16_t>(static_cast<uint32_t>(travel) * progress / 5000);
}

void drawBootScreen() {
  const uint32_t elapsed = bootScreen.elapsed(millis());
  const String version = String("FW ") + APP_VERSION;
  matrix.fillScreen(0);
  drawLine(0, 0, bootHeadingText, cyan);
  drawLine(bootTextX(version, elapsed), 8, version, white);
  drawLine(bootTextX(bootSiteText, elapsed), 16, bootSiteText, yellow);
  if (bootShowIp.load(std::memory_order_relaxed)) {
    const String address = WiFi.status() == WL_CONNECTED
        ? String("IP ") + WiFi.localIP().toString()
        : String(uiText("WLAN VERBINDET...", "WIFI CONNECTING..."));
    drawLine(0, 24, address, green);
  }
  showMatrix();
}
#endif


void drawWifiSetupPage() {
  matrix.fillScreen(0);
  drawLine(0, 0, "WLAN SETUP", yellow);
  const String ssidText = "SSID " + wifiSetupAccessPointSsid;
  const uint32_t scrollDuration = scrollingTextDuration(ssidText);
  const uint32_t scrollElapsed = scrollDuration
      ? millis() % scrollDuration : 0;
  drawLine(scrollingTextX(ssidText, scrollElapsed), 8, ssidText, cyan);
  drawLine(0, 16, String("PW ") + WIFI_SETUP_AP_PASSWORD, orange);
  drawLine(0, 24, "CONFIG IP 192.168.4.1", green);
  showMatrix();
}


bool flightHasMultiHopRoute() {
  const int firstSeparator = flight.routeCodes.indexOf('-');
  return firstSeparator >= 0 &&
         flight.routeCodes.indexOf('-', firstSeparator + 1) >= 0;
}


void drawAirportNamesPage() {
  drawLine(0, 0, uiText("Flughaefen", "Airports"), cyan);
  drawCurrentSpecialIcon(matrixLayoutWidth() - 14);
  const uint32_t elapsed = millis() - currentPageStarted;
  if (flightHasMultiHopRoute()) {
    String codes = displayAscii(flight.routeCodes);
    codes.replace("-", ">");
    const String names = displayAscii(flight.routeNames);
    drawLine(airportTextX(codes, matrixLayoutWidth(), elapsed), 11, codes, white);
    drawLine(airportTextX(names, matrixLayoutWidth(), elapsed), 22, names, yellow);
    return;
  }
  String originText = "S " + (flight.originName.length() ?
      flight.originName : (flight.origin.length() ? flight.origin : uiText("unbekannt", "unknown")));
  String destinationText = "Z " + (flight.destinationName.length() ?
      flight.destinationName : (flight.destination.length() ? flight.destination : uiText("unbekannt", "unknown")));
  originText = displayAscii(originText);
  destinationText = displayAscii(destinationText);
  drawLine(airportTextX(originText, matrixLayoutWidth(), elapsed), 11, originText, white);
  drawLine(airportTextX(destinationText, matrixLayoutWidth(), elapsed), 22, destinationText, yellow);
}


bool airportNamesPageHasData() {
  return flight.routeCodes.length() || flight.originName.length() || flight.origin.length() ||
         flight.destinationName.length() || flight.destination.length();
}


uint32_t airportNamesPageDuration() {
  if (flightHasMultiHopRoute()) {
    String codes = displayAscii(flight.routeCodes);
    codes.replace("-", ">");
    return max(airportScrollDuration(codes, matrixLayoutWidth()),
               airportScrollDuration(displayAscii(flight.routeNames), matrixLayoutWidth()));
  }
  String originText = displayAscii("S " + (flight.originName.length() ?
      flight.originName : flight.origin));
  String destinationText = displayAscii("Z " + (flight.destinationName.length() ?
      flight.destinationName : flight.destination));
  return max(airportScrollDuration(originText, matrixLayoutWidth()),
             airportScrollDuration(destinationText, matrixLayoutWidth()));
}


constexpr uint32_t CUSTOM_SCROLL_PAUSE_MS = 500;
constexpr uint16_t CUSTOM_SCROLL_PIXEL_MS[] = {120, 80, 25};


uint16_t customScrollPixelMs() {
  return CUSTOM_SCROLL_PIXEL_MS[customScrollSpeed];
}


const char *customScrollSpeedName() {
  switch (customScrollSpeed) {
    case 0: return "langsam";
    case 2: return "schnell";
    default: return "mittel";
  }
}


uint32_t customPageScrollDuration() {
  const uint32_t textWidth = customPageText.length() * 6UL;
  return CUSTOM_SCROLL_PAUSE_MS +
         (matrixLayoutWidth() + textWidth) * customScrollPixelMs() +
         CUSTOM_SCROLL_PAUSE_MS;
}


void drawCustomTextPage() {
  const uint32_t elapsed = millis() - currentPageStarted;
  const uint32_t textWidth = customPageText.length() * 6UL;
  int32_t x = matrixLayoutWidth();
  if (elapsed > CUSTOM_SCROLL_PAUSE_MS) {
    x -= (elapsed - CUSTOM_SCROLL_PAUSE_MS) / customScrollPixelMs();
  }
  const int32_t finalX = -static_cast<int32_t>(textWidth);
  if (x < finalX) x = finalX;
  drawLine(static_cast<int16_t>(x), 13, customPageText, cyan);
  drawCurrentSpecialIcon(matrixLayoutWidth() - 14);
}


void drawStatus(const String &line1, const String &line2) {
  matrix.fillScreen(0);
  drawLine(0, 8, clipped(line1, 21), yellow);
  drawLine(0, 18, clipped(line2, 21), blue);
  showMatrix();
}


String emergencyMeaning(const String &squawk) {
  if (squawk == "7500") return "HIJACK";
  if (squawk == "7600") return "RADIO";
  return "EMERGENCY";
}


void drawEmergencyPage() {
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  if (largeFullPagesEnabled()) {
    matrix.fillScreen(0);
    const String identity = clipped(displayAscii(flight.flight.length() ? flight.flight : flight.hex), 14);
    drawLine(2, 0, identity, white);
    if (flight.emergencyCount > 1) {
      const String position = String(flight.emergencyIndex) + "/" + String(flight.emergencyCount);
      drawLine(matrixLayoutWidth() - 2 - position.length() * 6, 0, position, white);
    }
    const String squawk = isEmergencySquawk(flight.squawk) ? flight.squawk : "7???";
    const uint16_t color = squawk == "7600" ? yellow : red;
    drawLine((matrixLayoutWidth() - 96) / 2, 15, squawk, color, 4);
    const String meaning = squawk == "7???" ? String("ALARM") : emergencyMeaning(squawk);
    drawLine((matrixLayoutWidth() - meaning.length() * 6) / 2, 54, meaning, color);
    return;
  }
#endif

  matrix.fillScreen(0);
  const String identity = flight.flight.length() ? flight.flight : flight.hex;
  const String position = flight.emergencyCount > 1
                              ? String(flight.emergencyIndex) + "/" +
                                    String(flight.emergencyCount)
                              : "";
  const uint8_t identityCharacters = position.length()
                                         ? 20 - position.length()
                                         : 21;
  drawLine(0, 0, clipped(identity, identityCharacters), white);
  if (position.length())
    drawLine(matrixLayoutWidth() - position.length() * 6, 0, position, white);

  const String squawk = isEmergencySquawk(flight.squawk)
                            ? flight.squawk
                            : "7???";
  const uint16_t alertColor = squawk == "7600" ? yellow : red;
  const int16_t squawkX = (matrixLayoutWidth() - squawk.length() * 12) / 2;
  drawLine(squawkX, 8, squawk, alertColor, 2);

  const String meaning = squawk == "7???"
                             ? "ALARM"
                             : emergencyMeaning(squawk);
  int16_t meaningX = (matrixLayoutWidth() - meaning.length() * 6) / 2;
  if (meaningX < 0) meaningX = 0;
  drawLine(meaningX, 24, meaning, alertColor);
}


bool aircraftIsInsideDisplayRadius() {
  if (flight.available && flight.emergency) return true;
  if(flight.tracked)return displayTrackingView.active && displayTrackingView.seen && uint32_t(millis()-displayTrackingView.seenAt)<=FlightTracking::FreshMs;
  const float allowedRadius = flight.specialType.length()
                                  ? displayRadiusKm * 2.0f
                                  : displayRadiusKm;
  return flight.available && !isnan(flight.distanceKm) &&
         flight.distanceKm <= allowedRadius;
}


bool weatherValueFresh(uint32_t updated) {
  return updated && millis() - updated <= MQTT_VALUE_STALE_MS;
}


String weatherCompassDirection(float degrees) {
  static const char *directionsDe[] = {
      "N", "NNO", "NO", "ONO", "O", "OSO", "SO", "SSO",
      "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
  static const char *directionsEn[] = {
      "N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
      "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
  while (degrees < 0.0f) degrees += 360.0f;
  while (degrees >= 360.0f) degrees -= 360.0f;
  const uint8_t index = static_cast<uint8_t>((degrees + 11.25f) / 22.5f) % 16;
  return uiEnglish ? directionsEn[index] : directionsDe[index];
}


WindWarning::Snapshot windWarningSnapshot() {
  WindWarning::Snapshot snapshot;
  snapshot.enabled=windWarningEnabled.load(std::memory_order_relaxed);
  snapshot.threshold=windWarningThreshold.load(std::memory_order_relaxed);
  if(weatherMutex && xSemaphoreTake(weatherMutex,pdMS_TO_TICKS(5))==pdTRUE){
    if(windWarningResetRequested.exchange(false))windWarningState.reset();
    windWarningState.configure(snapshot.enabled,snapshot.threshold);
    const uint32_t now=millis();
    snapshot=windWarningState.snapshot(now);
    if(windWarningDirectionValid)
      snapshot.direction=WindWarning::freshDirection(windDirectionDegrees,windDirectionUpdated,now,MQTT_VALUE_STALE_MS);
    xSemaphoreGive(weatherMutex);
  }
  return snapshot;
}

bool mqttWeatherAvailable() {
  if (!mqttWeatherEnabled || weatherMutex == nullptr) return false;
  bool available = false;
  if (xSemaphoreTake(weatherMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
    available = weatherValueFresh(windDirectionUpdated) ||
                weatherValueFresh(windSpeedUpdated) ||
                weatherValueFresh(windGustUpdated) ||
                weatherValueFresh(rainUpdated);
    xSemaphoreGive(weatherMutex);
  }
  return available;
}


void drawWeatherTrend(int centerX, int top, WeatherTrends::Direction direction, uint16_t color) {
  if (direction == WeatherTrends::Unavailable) return;
  if (direction == WeatherTrends::Stable) {
    matrix.drawFastHLine(centerX - 2, top + 2, 5, color);
    matrix.drawPixel(centerX + 1, top + 1, color);
    matrix.drawPixel(centerX + 1, top + 3, color);
    return;
  }
  matrix.drawFastVLine(centerX, top, 5, color);
  const int tip = direction == WeatherTrends::Rising ? top : top + 4;
  const int step = direction == WeatherTrends::Rising ? 1 : -1;
  matrix.drawPixel(centerX - 1, tip + step, color);
  matrix.drawPixel(centerX + 1, tip + step, color);
  matrix.drawPixel(centerX - 2, tip + 2 * step, color);
  matrix.drawPixel(centerX + 2, tip + 2 * step, color);
}

void drawCompactClimateDisplay(bool bmeAvailable, bool mqttAvailable) {
  (void)bmeAvailable;
  String direction;
  float speed = NAN;
  float gust = NAN;
  float rain = NAN;
  if (mqttAvailable &&
      xSemaphoreTake(weatherMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
    if (weatherValueFresh(windDirectionUpdated) &&
        isfinite(windDirectionDegrees))
      direction = weatherCompassDirection(windDirectionDegrees);
    if (weatherValueFresh(windSpeedUpdated)) speed = windSpeedKph;
    if (weatherValueFresh(windGustUpdated)) gust = windGustKph;
    if (weatherValueFresh(rainUpdated)) rain = rain24Mm;
    xSemaphoreGive(weatherMutex);
  }
  const String temperatureText = isfinite(ambientTemperatureC)
      ? String(ambientTemperatureC, 1) : "--";
  drawLine(0, 5, temperatureText, yellow);
  const int16_t degreeX = temperatureText.length() * 6 + 1;
  matrix.drawCircle(degreeX + 1, 6, 1, yellow);
  drawLine(degreeX + 4, 5, "C", yellow);
  const String humidityText = isfinite(relativeHumidityPercent)
      ? String(relativeHumidityPercent, 0) + "%" : "--%";
  const String pressureText = isfinite(airPressureHpa)
      ? String(airPressureHpa, 0) + "hPa" : "----hPa";
  const int16_t middleColumnCenterX = matrixLayoutWidth() / 2;
  const int16_t humidityX = middleColumnCenterX -
      static_cast<int16_t>(humidityText.length() * 3);
  const int16_t pressureX = matrixLayoutWidth() -
      static_cast<int16_t>(pressureText.length() * 6);
  const uint16_t humidityColor = moldRiskLevel == MoldRiskLevel::High
                                     ? red
                                     : moldRiskLevel == MoldRiskLevel::Elevated
                                           ? yellow
                                           : cyan;
  drawLine(humidityX, 5, humidityText, humidityColor);
  drawLine(pressureX, 5, pressureText, blue);
  drawWeatherTrend(matrixLayoutWidth() / 6, 13, displayWeatherSnapshot.trends[0].direction, yellow);
  drawWeatherTrend(middleColumnCenterX, 13, displayWeatherSnapshot.trends[1].direction, humidityColor);
  drawWeatherTrend(matrixLayoutWidth() * 5 / 6, 13, displayWeatherSnapshot.trends[2].direction, blue);


  drawLine(0, 18, direction.length() ? direction : "--", cyan);
  drawLine(24, 18, isfinite(speed) ? String(speed, 0) : "--", yellow);
  const String gustText = isfinite(gust) ? String(gust, 0) : "--";
  const int16_t gustX = middleColumnCenterX -
      static_cast<int16_t>(gustText.length() * 3);
  drawLine(gustX - 12, 18, uiText("B", "G"), orange);
  drawLine(gustX, 18, gustText, orange);
  String rainText = "--mm";
  if (isfinite(rain))
    rainText = String(rain, rain < 100.0f ? 1 : 0) + "mm";
  const int16_t rainX = matrixLayoutWidth() -
      static_cast<int16_t>(rainText.length() * 6);
  drawLine(rainX - 12, 18, "R", blue);
  drawLine(rainX, 18, rainText, blue);
}


bool radarGroundVisible(bool onGround) {
  return !radarHideGround.load(std::memory_order_relaxed) || !onGround;
}

uint16_t radarPointColor(const RadarPoint &point) {
  if (point.flags & RADAR_POINT_EMERGENCY) return red;
  if (point.flags & RADAR_POINT_SELECTED) return yellow;
  if (point.flags & RADAR_POINT_SPECIAL) return violet;
  if (point.flags & RADAR_POINT_GROUND) return orange;
  return cyan;
}


int16_t radarCenterX() { return matrixLayoutWidth() / 2; }
constexpr int16_t RADAR_CENTER_Y = 15;
constexpr int16_t RADAR_RADIUS_PIXELS = 15;
constexpr uint8_t RADAR_RADIUS_DOT_COUNT = RadarSweep::DotCount;
constexpr uint32_t RADAR_SWEEP_DRAW_INTERVAL_MS = RadarSweep::DrawIntervalMs;
constexpr uint32_t RADAR_SWEEP_SESSION_GAP_MS = 750;
// Cover the furthest viewport corner at the same scale on both axes:
// about 4.4 radii for 128x32 and 4.8 for 128x64, including rounding margin.
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
constexpr float RADAR_COVERAGE_RADIUS_FACTOR = 4.8F; // include 128x64 corners
#else
constexpr float RADAR_COVERAGE_RADIUS_FACTOR = 4.5F;
#endif


float radarCoverageRadiusKm() {
  return displayRadiusKm * RADAR_COVERAGE_RADIUS_FACTOR;
}


bool radarDataCollectionEnabled() {
  // Both variants expose the interactive web radar, independent of matrix pages.
  return true;
}


bool radarCollectionPass(uint8_t pass, bool selected, bool relevant, bool addedRowsOnly) {
  if (selected) return pass == 0;
  if (addedRowsOnly) return pass == 3;
  return pass == (relevant ? 1 : 2);
}


bool radarPointCoordinates(float distanceKm, float bearing,
                           int16_t &x, int16_t &y, int16_t width = MATRIX_WIDTH, bool fullViewport = false) {
  if (displayRadiusKm <= 0.0F || !isfinite(distanceKm) ||
      !isfinite(bearing)) return false;
  const float pixelsPerKm = RADAR_RADIUS_PIXELS / displayRadiusKm;
  const float relativeRadians = (bearing - viewHeading) * PI / 180.0F;
  x = width / 2 + static_cast<int16_t>(
      roundf(sinf(relativeRadians) * distanceKm * pixelsPerKm));
  y = RADAR_CENTER_Y - static_cast<int16_t>(
      roundf(cosf(relativeRadians) * distanceKm * pixelsPerKm));
  // Keep the legacy logical center at y=15. A 64-row viewport adds 16
  // rows at both ends; signed trail bytes already cover this range.
  return x >= 0 && x < width && y >= (fullViewport ? -16 : 0) &&
         y < (fullViewport ? 48 : 32);
}


// Rendering translation only: signed snapshots retain the legacy center at y=15.
int16_t radarDrawOffsetY = 0;
bool radarFullHeight = false;
#if FLIGHTWALL_HAS_MATRIX
bool radarSideLabels = false;
#endif
int16_t radarDisplayX(int16_t x) {
#if FLIGHTWALL_HAS_MATRIX
  if (radarSideLabels) return x + (matrixLayoutWidth() + IdleRadarLabels::SidebarWidth) / 2 - radarCenterX();
#endif
  return radarFullHeight ? RadarIdle::project(x, radarCenterX(), radarCenterX()) : x;
}
int16_t radarDisplayY(int16_t y) {
  return radarFullHeight ? RadarIdle::project(y, RADAR_CENTER_Y, 31) : y + radarDrawOffsetY;
}
void drawRadarPixel(int16_t x, int16_t y, uint16_t color) {
  if (x < 0 || x >= matrixLayoutWidth() ||
      y < (radarFullHeight ? -16 : 0) || y >= (radarFullHeight ? 48 : 32)) return;
  x = radarDisplayX(x); y = radarDisplayY(y);
#if FLIGHTWALL_HAS_MATRIX
  if (radarSideLabels && x < IdleRadarLabels::SidebarWidth) return;
#endif
  if (x >= 0 && x < matrixLayoutWidth() && y >= 0 && y < matrix.height())
    matrix.drawPixel(x, y, color);
}


void drawRadarRing() {
  for (uint8_t dot = 0; dot < RADAR_RADIUS_DOT_COUNT; ++dot) {
    const float angle = 2.0F * PI * dot / RADAR_RADIUS_DOT_COUNT;
    drawRadarPixel(
        radarCenterX() + static_cast<int16_t>(
            roundf(cosf(angle) * RADAR_RADIUS_PIXELS)),
        RADAR_CENTER_Y + static_cast<int16_t>(
            roundf(sinf(angle) * RADAR_RADIUS_PIXELS)),
        blue);
  }
}


void drawRadarRadius(bool footerLabels = false) {
#if FLIGHTWALL_HAS_MATRIX
  if (!radarShowRadius.load(std::memory_order_relaxed)) return;
  const int16_t bottom = radarFullHeight ? (footerLabels ? 56 : 64) : radarDrawOffsetY + 32;
  const auto label = RadarRadius::label(displayRadiusKm, matrixLayoutWidth(), bottom);
  // Emergency targets, even during their blink-off phase, always take priority.
  for (size_t i = 0; i < radarPointCount && i < RADAR_POINT_LIMIT; ++i) {
    const RadarPoint &point = radarPoints[i];
    if (!(point.flags & RADAR_POINT_EMERGENCY) || !radarGroundVisible(point.flags & RADAR_POINT_GROUND)) continue;
    int16_t x = 0, y = 0;
    if (radarPointCoordinates(point.distanceKm, point.bearing, x, y, matrixLayoutWidth(), radarFullHeight) &&
        label.intersects(radarDisplayX(x), radarDisplayY(y), (point.flags & RADAR_POINT_SELECTED) ? 1 : 0)) return;
  }
  RadarRadius::draw(matrix, label, 0x7bef);
#endif
}

void drawRadarPage() {
  const bool lineSweep = radarSweepLine.load(std::memory_order_relaxed);
  const uint16_t sweepDuration = radarSweepDurationMs.load(std::memory_order_relaxed);
  int16_t sweepX = 0, sweepY = 0;
  bool showSweep = false;
  const uint32_t now = millis();
  if (radarSweepIntervalSeconds > 0) {
    if (!radarSweepStarted ||
        now - radarSweepLastDraw > RADAR_SWEEP_SESSION_GAP_MS)
      radarSweepStarted = now;
    radarSweepLastDraw = now;
    const uint32_t sweepCycleMs = RadarSweep::cycleMs(radarSweepIntervalSeconds, sweepDuration);
    const uint32_t sweepElapsed =
        (now - radarSweepStarted) % sweepCycleMs;
    if (sweepElapsed < sweepDuration) {
      const uint8_t sweepDot = RadarSweep::step(sweepElapsed, sweepDuration);
      // Start at 12 o'clock and advance clockwise exactly once per interval.
      const float sweepAngle = -PI / 2.0F +
          2.0F * PI * sweepDot / RadarSweep::sampleCount(sweepDuration);
      sweepX = radarCenterX() + static_cast<int16_t>(
          roundf(cosf(sweepAngle) * RADAR_RADIUS_PIXELS));
      sweepY = RADAR_CENTER_Y + static_cast<int16_t>(
          roundf(sinf(sweepAngle) * RADAR_RADIUS_PIXELS));
      showSweep = true;
    }
  } else {
    radarSweepStarted = 0;
    radarSweepLastDraw = now;
  }
  if (lineSweep) drawRadarRing();
  if (showSweep && lineSweep) {
    const uint8_t channel = ((green >> 5) & 63) * 255 / 63;
    const uint8_t dim = min(channel, static_cast<uint8_t>(max(36, channel / 3)));
    matrix.drawLine(radarDisplayX(radarCenterX()), radarDisplayY(RADAR_CENTER_Y),
                    radarDisplayX(sweepX), radarDisplayY(sweepY),
                    matrix.color565(0, dim, 0));
  }
  // Trails stay above the beam; own position and live targets are drawn last.
  if (displayedRadarTrailsEnabled && radarTrailStorage && transitionPercent > 0) {
    const uint32_t now = millis();
    for (size_t i = 0; i < radarPointCount; ++i) {
      const RadarPoint &point = radarPoints[i];
      if (!radarGroundVisible(point.flags & RADAR_POINT_GROUND)) continue;
      const uint16_t base = radarPointColor(point);
      const auto &trail = radarTrailStorage->consumer[i];
      for (uint8_t j = 0; j < trail.trailCount; ++j) {
        const RadarTrailDot &dot = trail.trail[j];
        const uint32_t age = now - dot.time;
        if (age >= RadarTrails::LifetimeMs) continue;
        // At minimum brightness a distinct darker native level is impossible.
        // Keep nonzero channels at the first visible level, never above base.
        const uint8_t level = age < 30000 ? 3 : 1;
        auto dimChannel = [level](uint8_t channel) -> uint8_t {
          if (!channel) return 0;
          return min(channel, static_cast<uint8_t>(max(36, channel * level / 7)));
        };
        const uint16_t color = matrix.color565(
            dimChannel(((base >> 11) & 31) * 255 / 31),
            dimChannel(((base >> 5) & 63) * 255 / 63),
            dimChannel((base & 31) * 255 / 31));
        drawRadarPixel(dot.x + radarCenterX() - MATRIX_WIDTH / 2, dot.y, color);
      }
    }
  }
  if (!lineSweep) drawRadarRing();
  if (showSweep && !lineSweep) drawRadarPixel(sweepX, sweepY, white);
  // Own position remains visible even when no aircraft is present.
  drawRadarPixel(radarCenterX(), RADAR_CENTER_Y, green);
  drawRadarPixel(radarCenterX() - 1, RADAR_CENTER_Y, green);
  drawRadarPixel(radarCenterX() + 1, RADAR_CENTER_Y, green);
  drawRadarPixel(radarCenterX(), RADAR_CENTER_Y - 1, green);
  drawRadarPixel(radarCenterX(), RADAR_CENTER_Y + 1, green);

  const bool blinkOn = (millis() / 500U) % 2U == 0;
  for (uint8_t pass = 0; pass < 2; ++pass) {
    for (size_t index = 0; index < radarPointCount; ++index) {
      const RadarPoint &point = radarPoints[index];
      if (!radarGroundVisible(point.flags & RADAR_POINT_GROUND)) continue;
      const bool selectedPoint = point.flags & RADAR_POINT_SELECTED;
      if (selectedPoint != (pass == 1)) continue;
      if ((point.flags & RADAR_POINT_EMERGENCY) && !blinkOn) continue;
      int16_t x = 0;
      int16_t y = 0;
      if (!radarPointCoordinates(point.distanceKm, point.bearing, x, y, matrixLayoutWidth(), radarFullHeight))
        continue;
      const uint16_t color = radarPointColor(point);
      drawRadarPixel(x, y, color);
      if (selectedPoint) {
        drawRadarPixel(x - 1, y, color);
        drawRadarPixel(x + 1, y, color);
        drawRadarPixel(x, y - 1, color);
        drawRadarPixel(x, y + 1, color);
      }
    }
  }
  drawRadarRadius();
}


#if FLIGHTWALL_HAS_MATRIX
IdleRadarLabels::Rotation idleRadarRotation;
constexpr int16_t IDLE_RADAR_LABEL_Y = 56;

bool idleRadarLabelVisible(size_t index) {
  if (!radarTrailStorage || index >= radarPointCount || index >= RADAR_POINT_LIMIT) return false;
  const RadarPoint &point = radarPoints[index];
  if (!point.identity || !radarTrailStorage->consumer[index].callsign[0] ||
      !radarGroundVisible(point.flags & RADAR_POINT_GROUND) ||
      !(point.distanceKm > displayRadiusKm)) return false;
  int16_t x = 0, y = 0;
  if (!radarPointCoordinates(point.distanceKm, point.bearing, x, y, matrixLayoutWidth(), radarFullHeight)) return false;
  if (radarSideLabels)
    return radarDisplayX(x) >= IdleRadarLabels::SidebarWidth && radarDisplayX(x) < matrixLayoutWidth();
  return radarDisplayY(y) < IDLE_RADAR_LABEL_Y;
}

void drawIdleRadarFocus(uint8_t index) {
  const RadarPoint &point = radarPoints[index];
  if (point.flags & RADAR_POINT_EMERGENCY) return;
  int16_t x = 0, y = 0;
  if (!radarPointCoordinates(point.distanceKm, point.bearing, x, y, matrixLayoutWidth(), radarFullHeight)) return;
  const int8_t dx[] = {0, -1, 1, 0, 0}, dy[] = {0, 0, 0, -1, 1};
  for (uint8_t dot = 0; dot < 5; ++dot) {
    bool emergencyPixel = false;
    // Never paint over an emergency target, including its blink-off phase.
    for (size_t j = 0; j < radarPointCount && j < RADAR_POINT_LIMIT; ++j) {
      const RadarPoint &other = radarPoints[j];
      if (!(other.flags & RADAR_POINT_EMERGENCY) || !radarGroundVisible(other.flags & RADAR_POINT_GROUND)) continue;
      int16_t ex = 0, ey = 0;
      if (!radarPointCoordinates(other.distanceKm, other.bearing, ex, ey, matrixLayoutWidth(), radarFullHeight)) continue;
      const int difference = abs(x + dx[dot] - ex) + abs(y + dy[dot] - ey);
      if (difference == 0 || ((other.flags & RADAR_POINT_SELECTED) && difference <= 1)) emergencyPixel = true;
    }
    if (!emergencyPixel) drawRadarPixel(x + dx[dot], y + dy[dot], yellow);
  }
}

void drawIdleSidebarRadar();
#if FLIGHTWALL_MATRIX_HEIGHT == 64
void drawIdleFullRadar() {
  radarFullHeight = true;
  if (matrixRadarLabels.load(std::memory_order_relaxed) == IdleRadarLabels::Sidebar && radarTrailStorage) {
    drawIdleSidebarRadar();
    radarFullHeight = false;
    return;
  }
  uint8_t visible[RADAR_POINT_LIMIT];
  uint8_t count = 0;
  for (size_t i = 0; i < radarPointCount && i < RADAR_POINT_LIMIT; ++i) {
    if (!idleRadarLabelVisible(i)) continue;
    uint8_t at = 0;
    while (at < count && radarPoints[visible[at]].identity < radarPoints[i].identity) ++at;
    if (at < count && radarPoints[visible[at]].identity == radarPoints[i].identity) continue;
    for (uint8_t j = count; j > at; --j) visible[j] = visible[j - 1];
    visible[at] = uint8_t(i); ++count;
  }
  drawRadarPage();
  if (count) {
    const uint8_t focus = idleRadarRotation.select(millis(), count,
        [&](uint8_t i) { return radarPoints[visible[i]].identity; });
    drawIdleRadarFocus(visible[focus]);
    const auto page = IdleRadarLabels::pageFor(count, focus, matrixLayoutWidth(),
        [&](uint8_t i) { return IdleRadarLabels::textWidth(radarTrailStorage->consumer[visible[i]].callsign); });
    matrix.fillRect(0, IDLE_RADAR_LABEL_Y, matrixLayoutWidth(), 8, 0);
    matrix.setFont(nullptr); matrix.setTextSize(1); matrix.setTextWrap(false);
    int16_t x = 1;
    for (uint8_t i = page.first; i < page.end; ++i) {
      const uint8_t index = visible[i];
      const char *name = radarTrailStorage->consumer[index].callsign;
      matrix.setTextColor((radarPoints[index].flags & RADAR_POINT_EMERGENCY) ? red : i == focus ? yellow : 0x7bef);
      matrix.setCursor(x, IDLE_RADAR_LABEL_Y); matrix.print(name);
      x += IdleRadarLabels::textWidth(name) + 5;
    }
  } else {
    idleRadarRotation.reset();
    if (radarTrailStorage) matrix.fillRect(0, IDLE_RADAR_LABEL_Y, matrixLayoutWidth(), 8, 0);
  }
  drawRadarRadius(true);
  radarFullHeight = false;
  showMatrix();
}
#endif
void drawIdleSidebarRadar() {
  if (!radarTrailStorage) { // Keep the existing safe full-width fallback.
    idleRadarRotation.reset();drawRadarPage();showMatrix();return;
  }
  radarSideLabels = true;
  uint8_t visible[RADAR_POINT_LIMIT];uint8_t count=0;
  for(size_t i=0;i<radarPointCount && i<RADAR_POINT_LIMIT;++i){
    if(!idleRadarLabelVisible(i))continue;
    uint8_t at=0;while(at<count && radarPoints[visible[at]].identity<radarPoints[i].identity)++at;
    if(at<count && radarPoints[visible[at]].identity==radarPoints[i].identity)continue;
    for(uint8_t j=count;j>at;--j)visible[j]=visible[j-1];
    visible[at]=uint8_t(i);++count;
  }
  drawRadarPage();
  matrix.fillRect(0,0,IdleRadarLabels::SidebarWidth,FLIGHTWALL_MATRIX_HEIGHT,0);
  matrix.fillRect(IdleRadarLabels::SidebarWidth-1,0,1,FLIGHTWALL_MATRIX_HEIGHT,0x2104);
  if(count){
    const uint8_t focus=idleRadarRotation.select(millis(),count,[&](uint8_t i){return radarPoints[visible[i]].identity;});
    drawIdleRadarFocus(visible[focus]);
    // Classic glyphs are seven pixels high: two blank rows on 128x64.
    const uint8_t pitch=FLIGHTWALL_MATRIX_HEIGHT==64?9:8;
    const uint8_t rows=(FLIGHTWALL_MATRIX_HEIGHT+pitch-7)/pitch;
    const uint8_t first=(focus/rows)*rows;
    matrix.setFont(nullptr);matrix.setTextSize(1);matrix.setTextWrap(false);
    for(uint8_t i=first;i<count && i<first+rows;++i){
      const uint8_t index=visible[i];char name[9];
      IdleRadarLabels::sidebarName(name,radarTrailStorage->consumer[index].callsign);
      matrix.setTextColor((radarPoints[index].flags & RADAR_POINT_EMERGENCY)?red:i==focus?yellow:0x7bef);
      matrix.setCursor(1,(i-first)*pitch);matrix.print(name);
    }
  }else idleRadarRotation.reset();
  drawRadarRadius();
  radarSideLabels = false;
  showMatrix();
}
#if FLIGHTWALL_MATRIX_HEIGHT == 32
void drawIdleSmallRadar() { drawIdleSidebarRadar(); }
#endif

#endif


void drawPersistentRadar() {
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  if (largeFullPagesEnabled() && aircraftIsInsideDisplayRadius()) return;
  // The radar keeps full configured brightness while only the top pages fade.
  const uint8_t savedTransition = transitionPercent;
  setTransitionPercent(100);
  radarDrawOffsetY = 32;
  drawRadarPage();
  radarDrawOffsetY = 0;
  setTransitionPercent(savedTransition);
#endif
}


bool quietHoursAreActive();

// Call after all normal content has been drawn, before publishing the frame.
void drawIdleIndicator() {
#if FLIGHTWALL_HAS_MATRIX
  if (!displayEnabled || quietHoursAreActive() ||
      (millis() / IDLE_BLINK_HALF_PERIOD_MS) % 2 != 0) return;
  const uint16_t *pixels = matrix.getBuffer();
  if (!pixels) return;
  const int16_t width = matrixLayoutWidth();
  for (int16_t y = 0; y < matrix.height(); ++y)
    for (int16_t x = 0; x < width; ++x)
      if (pixels[y * MATRIX_WIDTH + x]) return;
  matrix.drawPixel(0, matrix.height() - 1,
                   lastError.length() ? idleErrorPixel : idlePixel);
#endif
}


#if FLIGHTWALL_HAS_MATRIX
String airportBoardCode(uint32_t setting) {
  char code[5];
  AirportBoard::unpackCode(setting, code);
  return String(code);
}

struct AirportBoardLine {
  char clock[6]{};
  char callsign[9]{};
  char direction[6]{};
  bool arrival = false;

  bool operator==(const AirportBoardLine &other) const {
    return arrival == other.arrival && !strcmp(clock, other.clock) &&
        !strcmp(callsign, other.callsign) && !strcmp(direction, other.direction);
  }
};

void drawAirportBoardField(int x, int y, const char *oldText, const char *newText,
                           uint16_t oldColor, uint16_t newColor, int32_t elapsed,
                           bool prominent = false) {
  const size_t oldLength = strlen(oldText), newLength = strlen(newText);
  const uint8_t oldSize = prominent && oldLength <= 5 ? 2 : 1;
  const uint8_t newSize = prominent && newLength <= 5 ? 2 : 1;
  const int height = prominent ? 16 : 8;
  auto textY = [height](uint8_t size) { return (height - size * 8) / 2; };
  if (elapsed >= static_cast<int32_t>(AirportBoard::FlipMs) ||
      (oldColor == newColor && strcmp(oldText, newText) == 0)) {
    if (newLength) drawLine(x, y + textY(newSize), newText, newColor, newSize);
    return;
  }
  static GFXcanvas1 outgoing(60, 16), incoming(60, 16);
  auto paint = [&](GFXcanvas1 &canvas, const char *text, uint8_t size) {
    canvas.fillScreen(0);
    canvas.setTextWrap(false);
    canvas.setTextColor(1);
    canvas.setTextSize(size);
    canvas.setCursor(0, textY(size));
    canvas.print(text);
  };
  if (!outgoing.getBuffer() || !incoming.getBuffer()) {
    if (newLength) drawLine(x, y + textY(newSize), newText, newColor, newSize);
    return;
  }
  paint(outgoing, oldText, oldSize);
  paint(incoming, newText, newSize);
  const int width = max(oldLength * oldSize, newLength * newSize) * 6;
  const int cellWidth = 6 * (oldSize == newSize ? newSize : 2);
  for (int dx = 0; dx < width; ++dx) {
    const size_t cell = dx / cellWidth;
    const bool unchanged = oldSize == newSize && oldColor == newColor &&
        cell < oldLength && cell < newLength && oldText[cell] == newText[cell];
    const int32_t cellElapsed = unchanged ? static_cast<int32_t>(AirportBoard::FlipMs) :
        elapsed - static_cast<int32_t>(cell * AirportBoard::CellDelayMs);
    for (int dy = 0; dy < height; ++dy) {
      const auto pixel = AirportBoard::leafPixel(dy, height, cellElapsed);
      if (pixel.sourceY < 0) continue;
      auto &canvas = pixel.incoming ? incoming : outgoing;
      if (canvas.getPixel(dx, pixel.sourceY))
        matrix.drawPixel(x + dx, y + dy, pixel.incoming ? newColor : oldColor);
    }
  }
}

void drawAirportBoard(uint32_t setting) {
  static uint32_t cachedAirport = 0;
  static uint32_t lastRefresh = 0;
  static uint32_t pageStarted = 0;
  static AirportBoard::Rows rows;
  static String airportName;
  static AirportBoardLine previous[3], current[3];
  static uint32_t flipStarted = 0, lastDraw = 0;
  static bool pageVisible = false;
  const uint32_t airport = setting & ~AirportBoard::Enabled;
  const uint32_t now = millis();
  if (now - lastDraw > 1000 || airport != cachedAirport) pageVisible = false;
  lastDraw = now;
  if (airport != cachedAirport) {
    rows = {};
    airportName = "";
    pageStarted = now;
  }
  if ((airport != cachedAirport || now - lastRefresh >= 1000) &&
      xSemaphoreTake(applicationMutex, 0) == pdTRUE) {
    if (airport != cachedAirport) {
      airportName = displayAscii(airportDisplayName(airportBoardCode(airport)));
      cachedAirport = airport;
    }
    const bool wasEmpty = rows.count == 0;
    rows = {};
    for (size_t i = 0; i < dailyJournalCount; ++i) {
      const auto &entry = dailyJournal[i];
      rows.observe(airport, entry.lastSeen, entry.flight.c_str(), entry.routeCodes.c_str());
    }
    if (wasEmpty && rows.count) pageStarted = now;
    lastRefresh = now;
    xSemaphoreGive(applicationMutex);
  }

  const String code = airportBoardCode(airport);
  const int width = matrixLayoutWidth();
  const bool large = matrix.height() == 64;
  drawLine(2, 1, code + (uiEnglish ? "  FLIGHT LOG" : "  FLUGTAFEL"), yellow);
  matrix.drawFastHLine(2, 10, width - 4, cyan);
  if (!rows.count) {
    pageVisible = false;
    if (airportName.length() && airportName != code)
      drawLine(2, large ? 20 : 13, airportName.substring(0, (width - 4) / 6), white);
    drawLine(2, large ? 41 : 23, uiEnglish ? "AWAITING TRAFFIC" : "WARTE AUF VERKEHR", yellow);
    return;
  }

  constexpr uint32_t pageMs = 5000;
  const size_t pageSize = large ? 3 : 1;
  const size_t pages = (rows.count + pageSize - 1) / pageSize;
  const uint32_t elapsed = now - pageStarted;
  const size_t first = ((elapsed / pageMs) % pages) * pageSize;
  AirportBoardLine next[3]{};
  for (size_t i = 0; i < pageSize && first + i < rows.count; ++i) {
    const auto &row = rows.entries[first + i];
    auto &line = next[i];
    memcpy(line.clock, "--:--", sizeof(line.clock));
    if (row.seen > 1600000000) {
      struct tm local{};
      if (localtime_r(&row.seen, &local))
        strftime(line.clock, sizeof(line.clock), "%H:%M", &local);
    }
    memcpy(line.callsign, row.callsign, sizeof(line.callsign));
    snprintf(line.direction, sizeof(line.direction), "%c%.4s",
             row.arrival ? '<' : '>', row.remote);
    line.arrival = row.arrival;
  }
  if (!pageVisible || !std::equal(next, next + pageSize, current)) {
    std::copy(current, current + pageSize, previous);
    std::copy(next, next + pageSize, current);
    flipStarted = pageVisible ? now : now - AirportBoard::FlipMs - 2 * AirportBoard::RowDelayMs;
    pageVisible = true;
  }
  for (size_t i = 0; i < pageSize; ++i) {
    const auto &old = previous[i];
    const auto &line = current[i];
    const int32_t age = min(now - flipStarted, AirportBoard::FlipMs + 2 * AirportBoard::RowDelayMs);
    const int32_t elapsedMs = age - static_cast<int32_t>(i * AirportBoard::RowDelayMs);
    constexpr int compactCallsignY = 15;
    const int y = large ? 16 + i * 16 : compactCallsignY + 4;
    drawAirportBoardField(2, y, old.clock, line.clock, white, white, elapsedMs);
    drawAirportBoardField(large ? 36 : 34, large ? y : compactCallsignY,
                          old.callsign, line.callsign, white, white, elapsedMs, !large);
    drawAirportBoardField(width - 32, y, old.direction, line.direction,
                          old.arrival ? cyan : yellow, line.arrival ? cyan : yellow, elapsedMs);
  }
}
#endif

void drawIdleDisplay() {
  matrix.fillScreen(0);
#if FLIGHTWALL_HAS_MATRIX
  const uint32_t board = airportBoardSetting.load(std::memory_order_relaxed);
  if (board & AirportBoard::Enabled) {
    christmasIdleAnimation.reset();
    matrixRainAnimation.reset();
    drawAirportBoard(board);
    showMatrix();
    return;
  }
  if (christmasIdleEnabled.load(std::memory_order_relaxed)) {
    matrixRainAnimation.reset();
    christmasIdleAnimation.draw(millis(), matrixLayoutWidth(), matrix.height(),
        [](int x, int y, uint16_t color) { matrix.drawPixel(x, y, color); },
        christmasPterosaurEnabled.load(std::memory_order_relaxed), esp_random(),
        christmasUnicornEnabled.load(std::memory_order_relaxed));
    showMatrix();
    return;
  }
  christmasIdleAnimation.reset();
  if (matrixRainEnabled.load(std::memory_order_relaxed)) {
    matrixRainAnimation.draw(millis(), matrixLayoutWidth(), matrix.height(),
        [](int x, int y, uint16_t color) { matrix.drawPixel(x, y, color); });
    showMatrix();
    return;
  }
  matrixRainAnimation.reset();
#endif
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  // Called only when no eligible aircraft is inside the configured display radius.
  const uint8_t mode = matrixIdleRadar.load(std::memory_order_relaxed);
  if (mode == RadarIdle::Off) {
    drawIdleIndicator();
    showMatrix();
    return;
  }
  if (mode == RadarIdle::Full || !environmentIdleDisplayEnabled) {
    drawIdleFullRadar();
    return;
  }
#endif
  const bool bmeAvailable = environmentIdleDisplayEnabled &&
      (isfinite(ambientTemperatureC) || isfinite(relativeHumidityPercent) || isfinite(airPressureHpa));
  const bool mqttAvailable = environmentIdleDisplayEnabled &&
      mqttWeatherAvailable();
  if (bmeAvailable || mqttAvailable) {
    drawCompactClimateDisplay(bmeAvailable, mqttAvailable);
  }
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32
  else if (!environmentIdleDisplayEnabled &&
           radarIdleEnabled.load(std::memory_order_relaxed)) {
    // Sidebar applies only to idle radar, never aircraft/weather pages.
    drawIdleSmallRadar();
    return;
  }
#endif
  drawPersistentRadar();
  drawIdleIndicator();
  showMatrix();
}


bool selectEnabledPage() {
  for (uint8_t offset = 0; offset < PAGE_COUNT; ++offset) {
    const uint8_t slot = (currentPageSlot + offset) % PAGE_COUNT;
    const uint8_t page = pageOrder[slot];
    const bool pageHasContent =
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
        page != 7 &&
#endif
        (page != 3 || airportNamesPageHasData()) &&
        (page != 4 || customPageText.length());
    if (page < PAGE_COUNT && pageEnabled[page] && pageHasContent) {
      currentPageSlot = slot;
      return true;
    }
  }
  return false;
}


uint8_t currentConfiguredPage() {
  return largeFullPagesEnabled() && largeRadarPhase ? 7 : pageOrder[currentPageSlot];
}


void advancePage() {
  if (largeFullPagesEnabled()) {
    largeRadarPhase = !largeRadarPhase;
    if (largeRadarPhase) return;
  }
  currentPageSlot = (currentPageSlot + 1) % PAGE_COUNT;
  selectEnabledPage();
}


#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
// Four separated text bands; only existing 1-bit text scratch storage is reused.
struct LargePageContent {
  String rows[4];
  uint16_t colors[4];
  uint8_t sizes[4] = {2, 1, 1, 1};
  uint8_t y[4] = {0, 22, 38, 54};
  int16_t widths[4] = {0, 0, 0, 0};
  String altitude;
  int8_t altitudeRow = -1;
  int16_t altitudeWidth = 0;
};

LargePageContent largePageContent(uint8_t page) {
  LargePageContent content;
  content.rows[0] = clipped(displayAscii(flight.flight.length() ? flight.flight : flight.hex), 10);
  content.colors[0] = white;
  content.colors[1] = cyan;
  content.colors[2] = yellow;
  content.colors[3] = green;
  const String distance = isnan(flight.distanceKm) ? "? km" : String(flight.distanceKm, 1) + " km";
  const String altitude = flight.onGround ? uiText("am Boden", "on ground") :
      (isnan(flight.altitudeFt) ? "? ft" : String(static_cast<int>(round(flight.altitudeFt))) + " ft");
  const String speed = isnan(flight.speedKmh) ? "" : String(static_cast<int>(round(flight.speedKmh))) + " km/h";
  String route = flight.routeCodes.length() ? compactLoopRouteCodes() : compactRoute();
  String names = flight.routeNames.length() ? compactLoopRouteNames() :
      displayAscii(flight.originName.length() && flight.destinationName.length()
          ? flight.originName + " > " + flight.destinationName
          : flight.originName.length() ? flight.originName : flight.destinationName);
  if (!names.length()) names = route;
  const String cpa = "CPA " + (isnan(flight.cpaKm) ? String("? km") : String(flight.cpaKm, 1) + "km");
  String countdown = flight.motion == "departing" ? uiText("entfernt sich", "departing") : cpaCountdownText(flight);
  if (flight.motion != "departing" && countdown.length()) countdown = "in " + countdown;
  switch (page) {
    case 0:
      content.rows[1] = distance;
      content.sizes[1] = 2;
      content.colors[1] = yellow;
      content.rows[2] = altitude + (speed.length() ? "  " + speed : "");
      content.y[2] = 42;
      content.rows[3] = displayAscii(compactLookDirection(flight.relativeBearing));
      content.widths[3] = matrixLayoutWidth() - 16;
      content.y[3] = 56;
      break;
    case 1:
      content.rows[1] = displayedAirline();
      content.rows[2] = route;
      content.sizes[2] = route.length() <= 10 ? 2 : 1;
      content.y[2] = 36;
      content.rows[3] = speed;
      content.y[3] = 56;
      break;
    case 2:
      content.rows[1] = cpa;
      content.sizes[1] = cpa.length() <= 10 ? 2 : 1;
      content.colors[1] = green;
      content.rows[2] = countdown;
      content.y[2] = 42;
      content.colors[2] = flight.motion == "departing" ? orange : green;
      content.rows[3] = cpaPageDetails();
      content.colors[3] = aircraftColor();
      content.y[3] = 56;
      break;
    case 3:
      content.rows[1] = route;
      content.sizes[1] = route.length() <= 10 ? 2 : 1;
      content.rows[2] = flightHasMultiHopRoute() ? names :
          displayAscii("S " + (flight.originName.length() ? flight.originName : flight.origin));
      content.y[2] = 42;
      content.rows[3] = flightHasMultiHopRoute() ? String("") :
          displayAscii("Z " + (flight.destinationName.length() ? flight.destinationName : flight.destination));
      content.y[3] = 56;
      break;
    case 4:
      content.rows[1] = customPageText;
      content.sizes[1] = 2;
      content.y[1] = 30;
      content.rows[3] = uiText("Freitext", "Custom text");
      content.y[3] = 56;
      break;
    case 5:
      content.rows[1] = flight.type + (speed.length() ? "  " + speed : "");
      content.rows[2] = distance;
      content.altitudeRow = 2;
      content.rows[3] = cpa + (countdown.length() ? " " + countdown : "");
      break;
    default:
      content.rows[1] = displayedAirline();
      content.rows[2] = names;
      content.rows[3] = route;
      content.altitudeRow = 3;
      break;
  }
  if (content.altitudeRow >= 0) {
    content.altitude = altitude;
    content.altitudeWidth = min<int16_t>(altitude.length() * 6, matrixLayoutWidth() / 2);
    // Fixed height/indicator region; scrolling route/distance cannot overlap it.
    content.widths[content.altitudeRow] = matrixLayoutWidth() - content.altitudeWidth - 17;
  }
  for (String &row : content.rows) row = limitedAirportText(row);
  return content;
}

void drawLargeText(const String &text, uint8_t y, uint8_t size, uint16_t color, uint16_t pixelMs = 80, int16_t regionWidth = 0, int16_t regionX = 2) {
  if (!text.length() || !airportTextCanvas.getBuffer()) return;
  const int16_t width = regionWidth > 0 ? regionWidth : matrixLayoutWidth() - 4;
  const int16_t offset = LargeMatrixLayout::offset(text.length(), width, size, millis() - currentPageStarted, pixelMs);
  airportTextCanvas.fillScreen(0);
  airportTextCanvas.setFont(nullptr);
  airportTextCanvas.setTextWrap(false);
  airportTextCanvas.setTextSize(1);
  airportTextCanvas.setTextColor(1);
  airportTextCanvas.setCursor(0, 0);
  airportTextCanvas.print(text);
  for (int16_t x = 0; x < width; ++x) {
    const int16_t sourceX = (x - offset) / size;
    if (sourceX < 0 || sourceX >= AIRPORT_TEXT_CANVAS_WIDTH) continue;
    for (int16_t row = 0; row < 8 * size && y + row < 64; ++row) {
      if (airportTextCanvas.getPixel(sourceX, row / size)) matrix.drawPixel(x + regionX, y + row, color);
    }
  }
}

void drawLargeConfiguredPage(uint8_t page) {
  if (page == 7) {
    radarFullHeight = true;
    drawRadarPage();
    radarFullHeight = false;
    return;
  }
  const LargePageContent content = largePageContent(page);
  for (uint8_t row = 0; row < 4; ++row)
    drawLargeText(content.rows[row], content.y[row], content.sizes[row], content.colors[row], page == 4 && row == 1 ? customScrollPixelMs() : 80, content.widths[row]);
  if (content.altitudeRow >= 0) {
    const uint8_t row = content.altitudeRow;
    drawLargeText(content.altitude, content.y[row], 1, yellow, 80,
        content.altitudeWidth, 4 + content.widths[row]);
    if (!flight.onGround)
      drawCompactAltitudeIndicatorAt(matrixLayoutWidth() - 9, content.y[row]);
  }
  if (page == 0) drawLookArrowAt(flight.relativeBearing, matrixLayoutWidth() - 9, 56, yellow);
}

#endif

uint32_t largePageDuration(uint8_t page) {
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  if (page == 7) return 0;
  const LargePageContent content = largePageContent(page);
  uint32_t duration = 0;
  for (uint8_t row = 0; row < 4; ++row)
    duration = max(duration, LargeMatrixLayout::duration(content.rows[row].length(), content.widths[row] > 0 ? content.widths[row] : matrixLayoutWidth() - 4, content.sizes[row], page == 4 && row == 1 ? customScrollPixelMs() : 80));
  if (content.altitudeRow >= 0)
    duration = max(duration, LargeMatrixLayout::duration(content.altitude.length(), content.altitudeWidth, 1));
  return duration;
#else
  (void)page;
  return 0;
#endif
}


void drawConfiguredPage(uint8_t page) {
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  if (largeFullPagesEnabled()) { drawLargeConfiguredPage(page); return; }
#endif
  switch (page) {
    case 0: drawMainPage(); break;
    case 1: drawRoutePage(); break;
    case 2: drawCpaPage(); break;
    case 3: drawAirportNamesPage(); break;
    case 4: drawCustomTextPage(); break;
    case 5: drawCompactPage(); break;
    case 6: drawCompactAirportsPage(); break;
    default: drawRadarPage(); break;
  }
}


void clearMatrixBuffers() {
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  // Each split frame is fully cleared before drawing; avoid blanking the radar
  // between top-page transitions merely to clear the second DMA buffer.
  return;
#endif
  // Protomatter uses two frame buffers. Clear and swap twice so neither one
  // can expose pixels left by the previously active page.
  matrix.fillScreen(0);
  showMatrix();
  matrix.fillScreen(0);
  showMatrix();
}


void activatePage(uint8_t page, uint32_t now) {
  if (activeRenderedPage == static_cast<int8_t>(page)) return;
  clearMatrixBuffers();
  activeRenderedPage = page;
  currentPageStarted = now;
}


void resetPageTransition() {
#if FLIGHTWALL_HAS_MATRIX
  simplePageCycle.reset();
#endif
  largeRadarPhase = false;
  transitionPhase = TransitionPhase::Normal;
  currentPageStarted = 0;
  activeRenderedPage = -1;
  setTransitionPercent(100);
}


bool serviceDisplayTest() {
  const uint8_t command = displayTestCommand;
  displayTestCommand = 0;
  if (command == 1) {
    displayTestActive = true;
    displayTestStarted = millis();
    resetPageTransition();
  } else if (command == 2) {
    displayTestActive = false;
    resetPageTransition();
  }
  if (!displayTestActive) return false;

  constexpr uint32_t STAGE_MS = 1500;
  constexpr uint8_t STAGE_COUNT = 15;
  const uint32_t elapsed = millis() - displayTestStarted;
  if (elapsed >= STAGE_MS * STAGE_COUNT) {
    displayTestActive = false;
    resetPageTransition();
    return false;
  }

  // Use the configured brightness to avoid an unexpected full-current test.
  const uint16_t testRed = red;
  const uint16_t testGreen = green;
  const uint16_t testBlue = blue;
  const uint16_t testWhite = white;
  const uint8_t stage = elapsed / STAGE_MS;
  matrix.fillScreen(0);
  if (stage == 0) matrix.fillScreen(testRed);
  else if (stage == 1) matrix.fillScreen(testGreen);
  else if (stage == 2) matrix.fillScreen(testBlue);
  else if (stage == 3) matrix.fillScreen(testWhite);
  else if (stage == 4) {
    for (int16_t y = 0; y < matrix.height(); y += 4) {
      for (int16_t x = 0; x < matrixLayoutWidth(); x += 4) {
        if (((x / 4) + (y / 4)) % 2 == 0) {
          matrix.fillRect(x, y, 4, 4, testWhite);
        }
      }
    }
  } else if (stage == 5) {
    matrix.drawRect(0, 0, matrixLayoutWidth(), matrix.height(), testWhite);
    matrix.drawLine(0, 0, matrixLayoutWidth() - 1, matrix.height() - 1, testRed);
    matrix.drawLine(matrixLayoutWidth() - 1, 0, 0, matrix.height() - 1, testGreen);
    matrix.drawFastVLine(matrixLayoutWidth() / 2 - 1, 0, matrix.height(), testBlue);
    matrix.drawFastVLine(matrixLayoutWidth() / 2, 0, matrix.height(), testBlue);
  } else if (stage == 6) {
    drawLine(0, 0, "DISPLAYTEST", testWhite);
    drawLine(0, 11, "0123456789", testGreen);
    drawLine(0, 22, String("RGB ") + String(matrixLayoutWidth()) + "x" + String(matrix.height()), testBlue);
  } else if (stage == 7) {
    const int16_t bandWidth = matrixLayoutWidth() / 4;
    matrix.fillRect(0, 0, bandWidth, matrix.height(), testRed);
    matrix.fillRect(bandWidth, 0, bandWidth, matrix.height(), testGreen);
    matrix.fillRect(bandWidth * 2, 0, bandWidth, matrix.height(), testBlue);
    matrix.fillRect(bandWidth * 3, 0,
                    matrixLayoutWidth() - bandWidth * 3, matrix.height(), testWhite);
  } else {
    constexpr CompactIconKind TEST_ICONS[7] = {
        CompactIconKind::Helicopter, CompactIconKind::A380,
        CompactIconKind::Military, CompactIconKind::Police,
        CompactIconKind::Government, CompactIconKind::Ship,
        CompactIconKind::Generic};
    constexpr const char *TEST_LABELS[7] = {
        "Hubschrauber", "A380", "Militaer", "Polizei",
        "Regierung", "Luftschiff", "Sonstiger Typ"};
    const uint8_t iconIndex = stage - 8;
    const CompactIconKind kind = TEST_ICONS[iconIndex];
    drawLine(0, 1, "TYPEN-SYMBOL", testWhite);
    drawCompactSpecialIcon(kind, 0, 17, compactIconColor(kind));
    drawLine(20, 17, TEST_LABELS[iconIndex], compactIconColor(kind));
  }
  showMatrix();
  return true;
}


bool readLocalClock(struct tm &localClock) {
  const time_t now = time(nullptr);
  if (now < 1700000000) return false;
  localtime_r(&now, &localClock);
  return true;
}


bool quietHoursAreActive() {
  if (!quietHoursEnabled || quietHoursStartMinutes == quietHoursEndMinutes) {
    return false;
  }
  struct tm localClock;
  if (!readLocalClock(localClock)) return false;
  const uint16_t currentMinutes = localClock.tm_hour * 60 + localClock.tm_min;
  if (quietHoursStartMinutes < quietHoursEndMinutes) {
    return currentMinutes >= quietHoursStartMinutes &&
           currentMinutes < quietHoursEndMinutes;
  }
  return currentMinutes >= quietHoursStartMinutes ||
         currentMinutes < quietHoursEndMinutes;
}


#if FLIGHTWALL_HAS_MATRIX
bool christmasPreviewAllowed() {
  return displayEnabled && !quietHoursAreActive() && !flight.emergency &&
      !otaPreparing && !otaInProgress && !wifiSetupAccessPointActive && !bootScreenVisible &&
      !displayTestActive && !displayTestCommand &&
      !settingsWritePreparing && !settingsWriteInProgress &&
      !routeCacheWritePreparing && !routeCacheWriteInProgress;
}

bool serviceChristmasPreview() {
  using ChristmasIdle::Figure;
  const auto requested = static_cast<Figure>(christmasPreviewRequest.exchange(0));
  if (requested == Figure::None && christmasPreviewFigure == Figure::None) return false;
  if (!christmasPreviewAllowed()) {
    christmasPreviewFigure = Figure::None;
    return false;
  }
  const uint32_t now = millis();
  if (requested != Figure::None) {
    christmasPreviewFigure = requested;
    christmasPreviewStarted = now;
    christmasPreviewFromRight = (esp_random() & 1U) != 0;
    christmasPreviewAnimation = ChristmasIdle::Animation{};
  }
  const uint32_t elapsed = now - christmasPreviewStarted;
  if (elapsed >= ChristmasIdle::figureDuration(christmasPreviewFigure)) {
    christmasPreviewFigure = Figure::None;
    resetPageTransition();
    return false;
  }
  resetPageTransition();
  matrix.fillScreen(0);
  christmasPreviewAnimation.draw(now, matrixLayoutWidth(), matrix.height(),
      [](int x, int y, uint16_t color) { matrix.drawPixel(x, y, color); },
      false, 0, false, christmasPreviewFigure, elapsed, christmasPreviewFromRight);
  showMatrix();
  return true;
}
#endif

#if FLIGHTWALL_HAS_MATRIX
String finderDirection(float angle) {
  switch (AircraftFinder::directionSector(angle)) {
    case 0: return uiText("VORNE", "FRONT");
    case 1: return uiText("RECHTS VORNE", "FRONT RIGHT");
    case 2: return uiText("RECHTS", "RIGHT");
    case 3: return uiText("RECHTS HINTEN", "REAR RIGHT");
    case 4: return uiText("HINTEN", "REAR");
    case 5: return uiText("LINKS HINTEN", "REAR LEFT");
    case 6: return uiText("LINKS", "LEFT");
    case 7: return uiText("LINKS VORNE", "FRONT LEFT");
    default: return uiText("RICHTUNG ?", "DIRECTION ?");
  }
}

void drawFinderArrow(float angle, int x, int y, int radius) {
  if (!isfinite(angle)) return;
  const float radians = angle * PI / 180.0f;
  const float dx = sinf(radians), dy = -cosf(radians);
  const int tipX = x + static_cast<int>(roundf(dx * radius));
  const int tipY = y + static_cast<int>(roundf(dy * radius));
  const int tailX = x - static_cast<int>(roundf(dx * radius * 0.65f));
  const int tailY = y - static_cast<int>(roundf(dy * radius * 0.65f));
  const int backX = x + static_cast<int>(roundf(dx * radius * 0.25f));
  const int backY = y + static_cast<int>(roundf(dy * radius * 0.25f));
  const int wingX = static_cast<int>(roundf(-dy * radius * 0.6f));
  const int wingY = static_cast<int>(roundf(dx * radius * 0.6f));
  matrix.drawLine(tailX, tailY, tipX, tipY, yellow);
  matrix.drawLine(tipX, tipY, backX + wingX, backY + wingY, yellow);
  matrix.drawLine(tipX, tipY, backX - wingX, backY - wingY, yellow);
}

bool serviceAircraftFinder() {
  const uint32_t now = millis();
  const bool permitted = displayEnabled && !flight.emergency &&
      !otaPreparing && !otaInProgress && !wifiSetupAccessPointActive && !bootScreenVisible &&
      !displayTestActive && !displayTestCommand &&
      !settingsWritePreparing && !settingsWriteInProgress &&
      !routeCacheWritePreparing && !routeCacheWriteInProgress &&
      (!quietHoursAreActive() || quietMatrixDim.load(std::memory_order_relaxed)) &&
      static_cast<int32_t>(brightnessMessageUntil - now) <= 0 &&
      !christmasPreviewRequest.load() && christmasPreviewFigure == ChristmasIdle::Figure::None;
  const bool fresh = flight.available && flight.hasPosition &&
      lastSuccessfulPoll && now - lastSuccessfulPoll <= 15000U &&
      isfinite(flight.relativeBearing);
  const uint32_t requested = finderRequestRevision.load(std::memory_order_acquire);
  if (!aircraftFinderOverlay.update(now, requested, flight.finderSelectionRevision,
        flight.finderRequestedAt, aircraftFinderEnabled.load(std::memory_order_relaxed),
        permitted, fresh)) return false;

  resetPageTransition();
  matrix.fillScreen(0);
  const bool large = matrix.height() == 64;
  drawLine(2, 1, flight.flight.substring(0, 10), cyan, large ? 2 : 1);
  const String direction = finderDirection(flight.relativeBearing);
  const float elevation = flight.onGround ? NAN : AircraftFinder::elevationDegrees(
      flight.altitudeFt, flight.distanceKm, observerElevationM);
  String height;
  if (isfinite(elevation)) height = String(static_cast<int>(roundf(elevation))) +
      uiText(" GRAD HOCH", " DEG UP");
  const int32_t cpa = cpaCountdownSeconds(flight);
  String approach;
  if (cpa >= 0) approach = "CPA " + String(cpa) + "s";
  else if (flight.motion == "departing") approach = uiText("ENTFERNT SICH", "MOVING AWAY");
  else approach = uiText("CPA UNBEKANNT", "CPA UNKNOWN");

  if (large) {
    drawFinderArrow(flight.relativeBearing, 15, 30, 12);
    drawLine(34, 20, direction, yellow);
    if (height.length()) drawLine(34, 34, height, white);
    drawLine(2, 53, approach, green);
  } else if ((aircraftFinderOverlay.elapsed(now) / 2000U) % 2U == 0) {
    drawFinderArrow(flight.relativeBearing, 10, 21, 8);
    drawLine(25, 16, direction, yellow);
  } else {
    if (height.length()) drawLine(2, 13, height, white);
    drawLine(2, 23, approach, green);
  }
  showMatrix();
  return true;
}
#endif

#if FLIGHTWALL_HAS_MATRIX
// The simplified cycle is independent of every classic page selection and duration.
String simplePageAircraft;
bool simplePageHadRoute=false;
void simplePageText(const String &text, uint8_t y, uint16_t color,
                    int16_t width=0, int16_t x=0, uint8_t size=1) {
  const String safe = limitedAirportText(text);
  const int16_t available = width > 0 ? width : matrixLayoutWidth();
#if FLIGHTWALL_MATRIX_HEIGHT == 64
  drawLargeText(safe, y, size, color, 80, available, x);
#else
  (void)size;
  drawAirportRegion(safe, x, y, available,
      x + airportTextX(safe, available, millis()-currentPageStarted), color);
#endif
}
// Render the degree symbol ourselves: classic GFX fonts and ASCII cleanup do
// not reliably provide U+00B0. Reserve one character cell and draw a 3x3 ring.
void drawTrackingText(const String &text, int16_t y, uint8_t size, uint16_t color,
                      int16_t regionWidth=0, int16_t regionX=0) {
  if(!size||y<0||y>=FLIGHTWALL_MATRIX_HEIGHT||!airportTextCanvas.getBuffer())return;
  String safe;safe.reserve(text.length());uint16_t degrees[16];uint8_t degreeCount=0;
  unsigned start=0;
  for(;;){
    const int next=text.indexOf("°",start);
    if(next<0){safe+=displayAscii(text.substring(start,text.length()));break;}
    safe+=displayAscii(text.substring(start,next));
    if(degreeCount<16 && safe.length()<128)degrees[degreeCount++]=safe.length();
    safe+=" ";start=next+2;
  }
  if(safe.length()>128)safe=safe.substring(0,128);
  if(!safe.length())return;
  airportTextCanvas.fillScreen(0);airportTextCanvas.setFont(nullptr);
  airportTextCanvas.setTextWrap(false);airportTextCanvas.setTextSize(1);
  airportTextCanvas.setTextColor(1);airportTextCanvas.setCursor(0,0);
  airportTextCanvas.print(safe);
  for(uint8_t i=0;i<degreeCount;++i){
    const int16_t x=degrees[i]*6;
    airportTextCanvas.fillRect(x,0,6,8,0);
    for(int8_t dy=0;dy<3;++dy)for(int8_t dx=0;dx<3;++dx)
      if(dx!=1||dy!=1)airportTextCanvas.drawPixel(x+1+dx,dy,1);
  }
  const int16_t width=regionWidth>0?regionWidth:matrixLayoutWidth()-regionX;
  if(width<=0)return;
  const int16_t offset=LargeMatrixLayout::offset(safe.length(),width,size,millis()-currentPageStarted);
  const int16_t left=std::max<int16_t>(0,regionX),right=std::min<int16_t>(matrixLayoutWidth(),regionX+width);
  for(int16_t x=left;x<right;++x){
    const int16_t shifted=x-regionX-offset;
    if(shifted<0)continue;
    const int16_t sourceX=shifted/size;
    if(sourceX>=AIRPORT_TEXT_CANVAS_WIDTH)continue;
    for(int16_t dy=0;dy<8*size && y+dy<FLIGHTWALL_MATRIX_HEIGHT;++dy)
      if(airportTextCanvas.getPixel(sourceX,dy/size))matrix.drawPixel(x,y+dy,color);
  }
}
String trackingDegrees(float value,bool signedValue=false) {
  if(!isfinite(value))return "--";
  const int degrees=signedValue?static_cast<int>(roundf(value)):static_cast<int>(roundf(value))%360;
  return String(signedValue&&degrees>0?"+":"")+String(degrees)+"°";
}
String trackingTargetLine(const TrackingNavigation::Values&nav,bool compact) {
  if(!isfinite(nav.bearing))return uiText("ZIEL --","TARGET --");
  String result=String(TrackingNavigation::compass(nav.bearing,uiEnglish));
  if(compact && isfinite(nav.relative))return result+" "+TrackingNavigation::relativeText(nav.relative,uiEnglish)+" "+trackingDegrees(nav.relative,true);
  return String(uiText("ZIEL ","TARGET "))+result+" "+trackingDegrees(nav.bearing);
}
String trackingCourseLine(const TrackingNavigation::Values&nav) {
  return String(uiText("KURS ","COURSE "))+(isfinite(nav.course)?String(TrackingNavigation::compass(nav.course,uiEnglish))+" "+trackingDegrees(nav.course):String("--"));
}
void drawFlightTrackingPage(bool fresh) {
  const uint32_t now=millis();const auto&v=displayTrackingView;
  static String previousCall;static bool previousFresh=false;static uint32_t started=0;
  if(activeRenderedPage!=119||previousCall!=v.callsign||previousFresh!=fresh){
    resetPageTransition();activatePage(119,now);started=now;previousCall=v.callsign;previousFresh=fresh;
  }
  matrix.fillScreen(0);
  const int16_t width=matrixLayoutWidth();
  const String state=fresh?String(FlightTracking::text(v.phase,uiEnglish)):String(v.seen?uiText("SIGNAL VERLOREN","SIGNAL LOST"):uiText("WARTE AUF POSITION","WAITING FOR POSITION"));
  if(!fresh){
    drawTrackingText(String(v.callsign)+" TRK",0,1,white);
    drawTrackingText(state,FLIGHTWALL_MATRIX_HEIGHT==64?16:8,1,yellow);
    drawTrackingText(uiText("KEINE AKTUELLE POSITION","NO CURRENT POSITION"),FLIGHTWALL_MATRIX_HEIGHT==64?32:16,1,cyan);
    drawTrackingText(v.seen?String(uint32_t(now-v.seenAt)/1000)+"s":String(""),FLIGHTWALL_MATRIX_HEIGHT==64?48:24,1,white);
    showMatrix();return;
  }
  const uint32_t elapsed=uint32_t(now-started);
  const uint8_t page=(elapsed/8000U)%2;
  currentPageStarted=started+(elapsed/8000U)*8000U;
  const String geography=v.place.name[0]?String("~ ")+v.place.name:uiText("ORT UNBEKANNT","LOCATION UNKNOWN");
#if FLIGHTWALL_MATRIX_HEIGHT == 64
  drawTrackingText(v.callsign,0,1,white,width-28,2);
  drawTrackingText(page?"2/2":"1/2",0,1,cyan,18,width-20);
  if(!page){
    drawTrackingText(uiText("ENTFERNUNG","DISTANCE"),11,1,cyan,80,2);
    const String distance=isfinite(v.navigation.distanceKm)?String(v.navigation.distanceKm,v.navigation.distanceKm>=100?0:1)+"km":String("--km");
    drawTrackingText(distance,21,2,white,80,2);
    if(isfinite(v.navigation.relative))drawFinderArrow(v.navigation.relative,width-20,27,14);
    else drawTrackingText("?",21,2,yellow,24,width-28);
    const String direction=isfinite(v.navigation.relative)?finderDirection(v.navigation.relative)+" "+trackingDegrees(v.navigation.relative,true):uiText("RICHTUNG UNBEKANNT","DIRECTION UNKNOWN");
    drawTrackingText(direction,44,1,yellow,width-4,2);
    drawTrackingText(trackingCourseLine(v.navigation),56,1,cyan,width-4,2);
  }else{
    const bool hasDestination=v.destination.code[0];
    drawTrackingText(state,hasDestination?12:14,1,yellow,width-4,2);
    if(hasDestination){
      String target=String(uiText("ZIEL ","DEST "))+v.destination.code;
      if(v.destination.name[0] && String(v.destination.name)!=String(v.destination.code))target+=String(" ")+v.destination.name;
      drawTrackingText(target,22,1,white,width-4,2);
    }
    drawTrackingText(geography,hasDestination?32:28,1,cyan,width-4,2);
    drawTrackingText(uiText("HOEHE ft","ALT ft"),v.destination.code[0]?42:40,1,cyan,68,2);
    drawTrackingText("km/h",v.destination.code[0]?42:40,1,cyan,width-78,76);
    drawTrackingText(isfinite(flight.altitudeFt)?String(flight.altitudeFt,0):String("--"),v.destination.code[0]?50:48,2,white,68,2);
    drawTrackingText(isfinite(flight.speedKmh)?String(flight.speedKmh,0):String("--"),v.destination.code[0]?50:48,2,white,width-78,76);
  }
#else
  const String distance=String(uiText("ENTF ","DIST "))+(isfinite(v.navigation.distanceKm)?String(v.navigation.distanceKm,1)+"km":String("--"));
  const String metrics=(isfinite(flight.altitudeFt)?String(flight.altitudeFt,0)+"ft":"--ft")+String(" ")+(isfinite(flight.speedKmh)?String(flight.speedKmh,0)+"km/h":"--km/h");
  drawTrackingText(String(v.callsign)+(page?" 2/2":" 1/2"),0,1,white);
  if(!page){drawTrackingText(distance,8,1,white);drawTrackingText(trackingTargetLine(v.navigation,true),16,1,yellow);drawTrackingText(trackingCourseLine(v.navigation),24,1,cyan);}
  else{
    drawTrackingText(state,8,1,yellow);
    const bool showDestination=v.destination.code[0] && (elapsed%8000U)<4000U;
    drawTrackingText(showDestination?String(uiText("ZIEL ","DEST "))+v.destination.code:geography,16,1,cyan);
    drawTrackingText(metrics,24,1,white);
  }
#endif
  showMatrix();
}

String simplePageCpa() {
  if (!isfinite(flight.cpaKm) || flight.cpaKm < 0) return "CPA --";
  String result = "CPA " + String(flight.cpaKm, 1) + "km";
  const int seconds = cpaCountdownSeconds(flight);
  if (seconds >= 0) result += String(" ") + uiText("IN ", "IN ") + String(seconds) + "s";
  else if (flight.motion != "departing" && isfinite(flight.cpaMinutes) && flight.cpaMinutes > 3)
    result += String(" ") + String(flight.cpaMinutes, 0) + "min";
  return result;
}
bool simplePageHasRoute() {
  return flight.routeCodes.length() || flight.routeNames.length() ||
      flight.origin.length() || flight.destination.length() ||
      flight.originName.length() || flight.destinationName.length();
}
String simplePageRoute(bool names) {
  if (!simplePageHasRoute()) return "";
  if (!names) return flight.routeCodes.length() ? compactLoopRouteCodes() : compactRoute();
  if (flight.routeNames.length()) return compactLoopRouteNames();
  if (flight.originName.length() && flight.destinationName.length())
    return flight.originName+" > "+flight.destinationName;
  return flight.originName.length() ? flight.originName : flight.destinationName;
}
String simplePageRouteLine() {
  const String codes=simplePageRoute(false), names=simplePageRoute(true);
  if (!codes.length()) return names;
  if (!names.length() || names==codes) return codes;
  return codes+"  "+names;
}
String simplePageDistanceCpa() {
  String result=isfinite(flight.distanceKm)?String(flight.distanceKm,1)+"km":String("--km");
  result+=" CPA";
  result+=isfinite(flight.cpaKm) && flight.cpaKm>=0 ? String(flight.cpaKm,1)+"km" : String("--");
  const int seconds=cpaCountdownSeconds(flight);
  if (seconds>=0) result+=String(" ")+String(seconds)+"s";
  return result;
}
String simplePageType() {
  String type=flight.typeDescription.length()?flight.typeDescription:flight.type;
  if (isfinite(flight.speedKmh)) type+=String("  ")+String(flight.speedKmh,0)+"km/h";
  return type;
}
String simplePageSpecialClass() {
  String category=flight.specialType;
  category.trim(); category.toUpperCase();
  if (!category.length()) return "";
  if (category.indexOf("BUNDESPOLIZEI")>=0) return uiText("BUNDESPOLIZEI","FEDERAL POLICE");
  if (category.indexOf("AIRFORCE")>=0) return uiText("LUFTWAFFE","AIR FORCE");
  switch (compactIconKind(category)) {
    case CompactIconKind::Military: return uiText("MILITAER","MILITARY");
    case CompactIconKind::Police: return uiText("POLIZEI","POLICE");
    case CompactIconKind::Government: return uiText("REGIERUNG","GOVERNMENT");
    case CompactIconKind::Helicopter: return uiText("HUBSCHRAUBER","HELICOPTER");
    case CompactIconKind::Ship: return uiText("LUFTSCHIFF","AIRSHIP");
    case CompactIconKind::A380: return "A380";
    default: return displayAscii(category);
  }
}
String simplePageAirline() {
  const String label=simplePageSpecialClass();
  String airline=flight.airline; airline.trim();
  if (!label.length()) return airline.length()?airline:String("--");
  String normalized=airline; normalized.toUpperCase();
  String category=flight.specialType; category.trim(); category.toUpperCase();
  if (!airline.length() || normalized=="UNKNOWN" || normalized==category || normalized==label)
    return label;
  return label+" | "+airline;
}
uint32_t simpleInformationDuration() {
  uint32_t duration=6000;
  for (const String &text : {simplePageAirline(), simplePageType(),
                            simplePageRoute(false), simplePageRoute(true)})
    duration=max(duration,airportScrollDuration(limitedAirportText(text),matrixLayoutWidth()));
#if FLIGHTWALL_MATRIX_HEIGHT == 32
  duration=max(duration,airportScrollDuration(limitedAirportText(simplePageRouteLine()),matrixLayoutWidth()));
#endif
  return duration;
}
void drawSimpleMatrixPages() {
  const uint32_t now=millis();
  const String identity=flight.hex+":"+flight.flight;
  const bool changed=identity!=simplePageAircraft;
  if (changed) simplePageAircraft=identity;
  const bool hasRoute=simplePageHasRoute();
  if (simplePageCycle.active && simplePageCycle.page==1 && !changed && hasRoute!=simplePageHadRoute) {
    // Route arrival starts a complete text cycle on the current information page.
    simplePageCycle.started=now;
    currentPageStarted=now;
  }
  simplePageHadRoute=hasRoute;
  const int countdown=cpaCountdownSeconds(flight);
  const uint32_t duration=simplePageCycle.page==0 ?
      (countdown>=0 && countdown<=30 ? 12000U : 8000U) :
      simplePageCycle.page==1 ? simpleInformationDuration() : 4000U;
  if (simplePageCycle.update(now,duration,changed)) {
    transitionPhase=TransitionPhase::Normal;
    setTransitionPercent(100);
    activatePage(120+simplePageCycle.page,now);
    // The full page is redrawn into both buffers; no classic fade carries over.
    currentPageStarted=now;
  }
  matrix.fillScreen(0);
  if (simplePageCycle.page==2) {
#if FLIGHTWALL_MATRIX_HEIGHT == 64
    radarFullHeight=true;
#endif
    drawRadarPage();
#if FLIGHTWALL_MATRIX_HEIGHT == 64
    radarFullHeight=false;
#endif
    showMatrix(); return;
  }
  const String callsign=flight.flight.length()?flight.flight:flight.hex;
  const String altitude=flight.onGround ? String(uiText("BODEN", "GROUND")) :
      isfinite(flight.altitudeFt) ? String(flight.altitudeFt,0)+"ft" : String("--ft");
  const String distance=isfinite(flight.distanceKm)?String(flight.distanceKm,1)+"km":String("--km");
  const String direction=finderDirection(flight.relativeBearing);
#if FLIGHTWALL_MATRIX_HEIGHT == 64
  simplePageText(callsign,0,aircraftColor(),flight.specialType.length()?matrixLayoutWidth()-18:matrixLayoutWidth(),0,2);
  drawCurrentSpecialIcon(matrixLayoutWidth()-14,4);
  if (simplePageCycle.page==0) {
    simplePageText(flight.type,18,white);
    simplePageText(distance,28,white,matrixLayoutWidth()/2);
    simplePageText(altitude,28,yellow,matrixLayoutWidth()/2-9,matrixLayoutWidth()/2);
    if (!flight.onGround) drawCompactAltitudeIndicatorAt(matrixLayoutWidth()-7,28);
    simplePageText(direction,42,yellow,matrixLayoutWidth()-18);
    drawFinderArrow(flight.relativeBearing,matrixLayoutWidth()-9,46,6);
    simplePageText(simplePageCpa(),56,green);
  } else {
    simplePageText(simplePageAirline(),20,white);
    simplePageText(simplePageType(),32,yellow);
    if (hasRoute) {
      simplePageText(simplePageRoute(false),44,white);
      simplePageText(simplePageRoute(true),56,green);
    } else {
      simplePageText(distance,44,white,matrixLayoutWidth()/2);
      simplePageText(altitude,44,yellow,matrixLayoutWidth()/2-9,matrixLayoutWidth()/2);
      if (!flight.onGround) drawCompactAltitudeIndicatorAt(matrixLayoutWidth()-7,44);
      drawFinderArrow(flight.relativeBearing,7,59,4);
      simplePageText(simplePageCpa(),56,green,matrixLayoutWidth()-18,18);
    }
  }
#else
  simplePageText(callsign,0,aircraftColor(),matrixLayoutWidth()-(flight.specialType.length()?46:30));
  drawCurrentSpecialIcon(matrixLayoutWidth()-42,0);
  simplePageText(clipped(flight.type,4),0,white,24,matrixLayoutWidth()-24);
  if (simplePageCycle.page==0) {
    simplePageText(distance,8,white,matrixLayoutWidth()/2);
    simplePageText(altitude,8,yellow,matrixLayoutWidth()/2-9,matrixLayoutWidth()/2);
    if (!flight.onGround) drawCompactAltitudeIndicatorAt(matrixLayoutWidth()-7,8);
    simplePageText(direction,16,yellow,matrixLayoutWidth()-18);
    drawFinderArrow(flight.relativeBearing,matrixLayoutWidth()-9,20,5);
    simplePageText(simplePageCpa(),24,green);
  } else {
    simplePageText(simplePageAirline(),8,white);
    simplePageText(simplePageType(),16,yellow);
    simplePageText(hasRoute ? simplePageRouteLine() : simplePageDistanceCpa(),24,green);
  }
#endif
  showMatrix();
}
#endif

#if FLIGHTWALL_HAS_MATRIX
bool serviceWindWarning() {
  static bool visible=false;
  static uint32_t lastDraw=0;
  static uint8_t savedPercent=100;
  const uint32_t now=millis();
  const auto w=windWarningSnapshot();
  const bool show=!flight.emergency && WindWarning::pageVisible(w,now);
  if(visible && uint32_t(now-lastDraw)<1000){
    const uint32_t paused=now-lastDraw;
    if(currentPageStarted)currentPageStarted+=paused;
    if(simplePageCycle.active)simplePageCycle.started+=paused;
    transitionStarted+=paused;
  }
  if(!show){
    if(visible)setTransitionPercent(!flight.emergency && activeRenderedPage>=0 && transitionPhase!=TransitionPhase::Normal?savedPercent:100);
    visible=false;return false;
  }
  if(!visible)savedPercent=transitionPercent;
  visible=true;lastDraw=now;
  setTransitionPercent(100);matrix.fillScreen(0);
  const bool hasDirection=isfinite(w.direction);
  const String gust=String(uiText("BOE ","GUST "))+String(w.peak,0)+"km/h";
  const String limit=String(uiText("AB ","AT "))+String(w.threshold)+"km/h";
  const String timer=String(w.remainingSeconds/60)+":"+(w.remainingSeconds%60<10?"0":"")+String(w.remainingSeconds%60);
  const String direction=hasDirection
      ? String(uiText("AKT. AUS ","NOW FROM "))+weatherCompassDirection(w.direction)
      : String(uiText("RICHTUNG UNBEKANNT","DIRECTION UNKNOWN"));
#if FLIGHTWALL_MATRIX_HEIGHT == 64
  simplePageText(uiText("WINDWARNUNG","WIND WARNING"),0,orange);
  simplePageText(uiText("BOE BIS","GUST UP TO"),8,yellow);
  simplePageText(String(w.peak,0)+"km/h",16,yellow,0,0,2);
  drawTrackingText(direction+(hasDirection?String(" ")+trackingDegrees(w.direction):String("")),38,1,white);
  simplePageText(limit+" "+timer,56,white);
#else
  simplePageText(uiText("WINDWARNUNG","WIND WARNING"),0,orange);
  simplePageText(gust,8,yellow);
  simplePageText(direction,16,white);
  simplePageText(limit+" "+timer,24,white);
#endif
  showMatrix();return true;
}
#endif

void drawDisplay() {
#if FLIGHTWALL_HAS_MATRIX
  if (serviceAircraftFinder()) return;
  if (serviceChristmasPreview()) return;
#endif
  if (otaPreparing) {
    setTransitionPercent(100);
    drawStatus("OTA UPDATE", uiText("BITTE WARTEN", "PLEASE WAIT"));
    return;
  }
  if (otaInProgress) {
    matrix.fillScreen(0);
    showMatrix();
    return;
  }
  if (routeCacheWritePreparing || routeCacheWriteInProgress ||
      settingsWritePreparing || settingsWriteInProgress) {
    resetPageTransition();
    matrix.fillScreen(0);
    showMatrix();
    return;
  }
  if (wifiSetupAccessPointActive) {
    resetPageTransition();
    drawWifiSetupPage();
    return;
  }
  if (serviceDisplayTest()) return;
  if (quietHoursAreActive()
#if FLIGHTWALL_HAS_MATRIX
      && !quietMatrixDim.load(std::memory_order_relaxed)
#endif
  ) {
    resetPageTransition();
    matrix.fillScreen(0);
    showMatrix();
    return;
  }
  if (static_cast<int32_t>(brightnessMessageUntil - millis()) > 0) {
    resetPageTransition();
    drawStatus(brightnessMessageTitle, brightnessMessageValue);
    return;
  }
  if (!displayEnabled) {
    resetPageTransition();
    matrix.fillScreen(0);
    showMatrix();
    return;
  }
#if FLIGHTWALL_HAS_MATRIX
  if (bootScreenVisible) {
    resetPageTransition();
    drawBootScreen();
    return;
  }
#endif
#if FLIGHTWALL_HAS_MATRIX
  if(serviceWindWarning())return;
#endif
  if (!aircraftIsInsideDisplayRadius()) {
#if FLIGHTWALL_HAS_MATRIX
    if(displayTrackingView.active){drawFlightTrackingPage(false);return;}
#endif
    resetPageTransition();
    drawIdleDisplay();
    return;
  }
#if FLIGHTWALL_HAS_MATRIX
  matrixRainAnimation.reset();
  christmasIdleAnimation.reset();
#endif
  if (lastSuccessfulPoll == 0 || millis() - lastSuccessfulPoll > (flight.tracked?FlightTracking::FreshMs:STALE_AFTER_MS)) {
    resetPageTransition();
    drawStatus(uiText("DATEN VERALTET", "STALE DATA"), lastError);
    return;
  }

  if (flight.emergency && emergencyPagePending) {
    const uint32_t now = millis();
    activatePage(127, now);
    if (now - currentPageStarted < EMERGENCY_PAGE_DURATION_MS) {
      matrix.fillScreen(0);
      drawEmergencyPage();
      drawPersistentRadar();
      showMatrix();
      return;
    }
    emergencyPagePending = false;
    largeRadarPhase = false;
    currentPageSlot = 0;
    currentPageStarted = 0;
    activeRenderedPage = -1;
    transitionPhase = TransitionPhase::Normal;
    setTransitionPercent(100);
  }

#if FLIGHTWALL_HAS_MATRIX
  if(flight.tracked && !flight.emergency){drawFlightTrackingPage(true);return;}
  if (matrixSimplePages.load(std::memory_order_relaxed)) {
    drawSimpleMatrixPages(); return;
  }
#endif
#if FLIGHTWALL_HAS_MATRIX
  simplePageCycle.reset();
#endif
  if (!selectEnabledPage()) {
    resetPageTransition();
    matrix.fillScreen(0);
    if (flight.emergency) {
      drawEmergencyPage();
    }
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
    else if (largeFullPagesEnabled()) {
      drawLargeConfiguredPage(pageEnabled[7] ? 7 : 0);
    } else drawMainPage();
#endif
    drawPersistentRadar();
    drawIdleIndicator();
    showMatrix();
    return;
  }

  const uint32_t now = millis();
  if (currentPageStarted == 0) currentPageStarted = now;
  const uint8_t page = currentConfiguredPage();
  uint32_t duration = pageDurationMs[page];
  if (largeFullPagesEnabled()) duration = max(duration, largePageDuration(page));
  else if (page == 2) duration = max(duration, cpaPageDuration());
  if (!largeFullPagesEnabled() && page == 3) duration = max(duration, airportNamesPageDuration());
  if (!largeFullPagesEnabled() && page == 4) duration = max(duration, customPageScrollDuration());
  if (!largeFullPagesEnabled() && page == 6) duration = max(duration, compactAirportsMinimumDuration());

  if (transitionPhase == TransitionPhase::Normal &&
      now - currentPageStarted >= duration) {
    if (smoothTransitions) {
      transitionPhase = TransitionPhase::FadeOut;
      transitionStarted = now;
    } else {
      advancePage();
      currentPageStarted = now;
    }
  }
  if (transitionPhase == TransitionPhase::FadeOut) {
    const uint32_t elapsed = now - transitionStarted;
    if (elapsed >= PAGE_TRANSITION_MS) {
      setTransitionPercent(0);
      advancePage();
      transitionPhase = TransitionPhase::FadeIn;
      transitionStarted = now;
    } else {
      setTransitionPercent(100 - elapsed * 100 / PAGE_TRANSITION_MS);
    }
  } else if (transitionPhase == TransitionPhase::FadeIn) {
    const uint32_t elapsed = now - transitionStarted;
    if (elapsed >= PAGE_TRANSITION_MS) {
      setTransitionPercent(100);
      transitionPhase = TransitionPhase::Normal;
    } else {
      setTransitionPercent(elapsed * 100 / PAGE_TRANSITION_MS);
    }
  }

  const uint8_t pageToDraw = currentConfiguredPage();
  activatePage(pageToDraw, now);
  matrix.fillScreen(0);
  drawConfiguredPage(pageToDraw);
  drawPersistentRadar();
  showMatrix();
}


void applyBrightnessIndex(uint8_t newIndex, bool showMessage) {
  if (newIndex >= BRIGHTNESS_LEVEL_COUNT) return;
  if (newIndex != brightnessIndex) {
    brightnessIndex = newIndex;
    updateColors();
  }
  if (showMessage) {
    brightnessMessageTitle = automaticBrightnessEnabled
                                 ? uiText("AUTO LICHT", "AUTO LIGHT")
                                 : uiText("HELLIGKEIT", "BRIGHTNESS");
    brightnessMessageValue = String(BRIGHTNESS_LEVELS[brightnessIndex]) + "%";
    brightnessMessageUntil = millis() + BRIGHTNESS_MESSAGE_MS;
  }
  Serial.print("Brightness: ");
  Serial.print(BRIGHTNESS_LEVELS[brightnessIndex]);
  Serial.println('%');
}


bool sendBh1750Command(uint8_t address, uint8_t command) {
  Wire.beginTransmission(address);
  Wire.write(command);
  return Wire.endTransmission() == 0;
}


bool beginBh1750At(uint8_t address) {
  Wire.beginTransmission(address);
  if (Wire.endTransmission() != 0) return false;
  return sendBh1750Command(address, 0x01) &&  // Power on
         sendBh1750Command(address, 0x07) &&  // Reset measurement register
         sendBh1750Command(address, 0x10);    // Continuous high resolution
}


bool findLightSensor() {
  lastLightSensorProbe = millis();
  const uint8_t addresses[] = {
      BH1750_PREFERRED_ADDRESS, BH1750_ALTERNATE_ADDRESS};
  for (const uint8_t address : addresses) {
    if (beginBh1750At(address)) {
      lightSensorAddress = address;
      lightSensorAvailable = true;
      lightSensorFailures = 0;
      filteredLux = NAN;
      Serial.printf("BH1750 found at 0x%02X\r\n", address);
      return true;
    }
  }
  lightSensorAvailable = false;
  lightSensorAddress = 0;
  Serial.println("BH1750 not found; using manual brightness");
  return false;
}


bool readBh1750(float &lux) {
  if (Wire.requestFrom(lightSensorAddress, static_cast<uint8_t>(2)) != 2) {
    return false;
  }
  const uint16_t raw = (static_cast<uint16_t>(Wire.read()) << 8) | Wire.read();
  lux = raw / 1.2f;
  return isfinite(lux) && lux >= 0.0f;
}


bool beginEnvironmentSensorAt(TwoWire &bus, uint8_t address, bool onStemma) {
  if (!environmentSensor.begin(address, &bus)) return false;
  environmentSensorAvailable = true;
  environmentSensorOnStemma = onStemma;
  environmentSensorAddress = address;
  environmentSensorFailures = 0;
  Serial.printf("BME280 found at 0x%02X on %s bus\r\n", address,
#if FLIGHTWALL_HAS_MATRIX
                onStemma ? "STEMMA QT" : "BH1750");
#else
                "GPIO 16/17");
#endif
  return true;
}


float pressureReducedToSeaLevel(float pressureHpa, float elevationM) {
  const float altitudeFactor = 1.0f - elevationM / 44330.0f;
  if (!isfinite(pressureHpa) || altitudeFactor <= 0.0f) return NAN;
  return pressureHpa / powf(altitudeFactor, 5.255f);
}


void resetMoldRisk() {
  dewPointC = NAN;
  moldCriticalSurfaceTemperatureC = NAN;
  moldRiskLevel = MoldRiskLevel::Unavailable;
  elevatedHumiditySince = 0;
  highHumiditySince = 0;
  lowHumiditySince = 0;
}


float magnusTemperature(float gamma) {
  constexpr float MAGNUS_A = 17.62f;
  constexpr float MAGNUS_B_C = 243.12f;
  if (!isfinite(gamma) || gamma >= MAGNUS_A) return NAN;
  return MAGNUS_B_C * gamma / (MAGNUS_A - gamma);
}


void updateMoldRisk(float temperatureC, float humidityPercent,
                    uint32_t now) {
  if (!isfinite(temperatureC) || !isfinite(humidityPercent) ||
      humidityPercent <= 0.0f || humidityPercent > 100.0f) {
    resetMoldRisk();
    return;
  }

  constexpr float MAGNUS_A = 17.62f;
  constexpr float MAGNUS_B_C = 243.12f;
  const float saturationTerm =
      MAGNUS_A * temperatureC / (MAGNUS_B_C + temperatureC);
  dewPointC = magnusTemperature(
      logf(humidityPercent / 100.0f) + saturationTerm);
  // Surface temperature at which the room-air water vapour reaches 80 % RH.
  moldCriticalSurfaceTemperatureC = magnusTemperature(
      logf((humidityPercent / 100.0f) / 0.80f) + saturationTerm);

  if (humidityPercent >= MOLD_HUMIDITY_ELEVATED_PERCENT) {
    if (!elevatedHumiditySince) elevatedHumiditySince = now;
    lowHumiditySince = 0;
  } else {
    elevatedHumiditySince = 0;
  }

  if (humidityPercent >= MOLD_HUMIDITY_HIGH_PERCENT) {
    if (!highHumiditySince) highHumiditySince = now;
  } else {
    highHumiditySince = 0;
  }

  const bool acute = humidityPercent >= MOLD_HUMIDITY_ACUTE_PERCENT;
  const bool sustainedHigh = highHumiditySince &&
      now - highHumiditySince >= MOLD_HIGH_DELAY_MS;
  if (acute || sustainedHigh) {
    moldRiskLevel = MoldRiskLevel::High;
    return;
  }

  if (moldRiskLevel == MoldRiskLevel::High) {
    if (humidityPercent < MOLD_HUMIDITY_ELEVATED_PERCENT) {
      if (!lowHumiditySince) lowHumiditySince = now;
      if (now - lowHumiditySince >= MOLD_CLEAR_DELAY_MS) {
        moldRiskLevel = MoldRiskLevel::Normal;
      }
    }
    return;
  }

  moldRiskLevel = humidityPercent >= MOLD_HUMIDITY_ELEVATED_PERCENT
                      ? MoldRiskLevel::Elevated
                      : MoldRiskLevel::Normal;
}


bool findEnvironmentSensor() {
  lastEnvironmentSensorProbe = millis();
  const uint8_t addresses[] = {
      BME280_PREFERRED_ADDRESS, BME280_ALTERNATE_ADDRESS};
  for (const uint8_t address : addresses) {
    if (beginEnvironmentSensorAt(Wire, address, false)) return true;
  }
#if FLIGHTWALL_HAS_MATRIX
  for (const uint8_t address : addresses) {
    if (beginEnvironmentSensorAt(environmentWire, address, true)) return true;
  }
#endif
  environmentSensorAvailable = false;
  environmentSensorAddress = 0;
  ambientTemperatureC = NAN;
  relativeHumidityPercent = NAN;
  stationPressureHpa = NAN;
  airPressureHpa = NAN;
  resetMoldRisk();
  Serial.println("BME280 not found");
  return false;
}


void serviceEnvironmentSensor() {
  const uint32_t now = millis();
  if (!environmentSensorAvailable) {
    if (now - lastEnvironmentSensorProbe >= ENVIRONMENT_SENSOR_RETRY_MS) {
      findEnvironmentSensor();
    }
    return;
  }
  if (now - lastEnvironmentSensorRead < ENVIRONMENT_SENSOR_INTERVAL_MS) return;
  lastEnvironmentSensorRead = now;

  const float temperature = environmentSensor.readTemperature();
  const float humidity = environmentSensor.readHumidity();
  const float pressure = environmentSensor.readPressure() / 100.0f;
  localClimate.values[0]=temperature;localClimate.values[1]=humidity;localClimate.values[2]=pressure;
  for(unsigned i=0;i<3;++i)localClimate.updated[i]=now;
  if (!isfinite(temperature) || !isfinite(humidity) || !isfinite(pressure)) {
    if (++environmentSensorFailures >= ENVIRONMENT_SENSOR_FAILURE_LIMIT) {
      environmentSensorAvailable = false;
      ambientTemperatureC = NAN;
      relativeHumidityPercent = NAN;
      stationPressureHpa = NAN;
      airPressureHpa = NAN;
      resetMoldRisk();
      Serial.println("BME280 stopped responding");
    }
    return;
  }
  environmentSensorFailures = 0;
  ambientTemperatureC = temperature;
  relativeHumidityPercent = humidity;
  stationPressureHpa = pressure;
  airPressureHpa = pressureReducedToSeaLevel(pressure, observerElevationM);

}


void updateWeatherTrends(const WeatherFallback::Resolved &weather, uint32_t now) {
  WeatherSnapshot next;
  next.epoch = weatherTrendEpoch.load(std::memory_order_relaxed);
  next.values[0] = weather.temperature;
  next.values[1] = weather.humidity;
  next.values[2] = weather.seaPressure;
  constexpr float thresholds[] = {0.3f, 2.0f, 0.5f};
  for (unsigned i = 0; i < 3; ++i) {
    next.sources[i] = weather.sources[i];
    next.updated[i] = weather.updated[i];
    if (weatherTrendHistory.available()) {
      const uint32_t window = i == 2 ? WeatherTrends::PressureWindowMs : WeatherTrends::ClimateWindowMs;
      const uint32_t ttl = weather.sources[i] == WeatherFallback::Bme280 ? 15000U : 900000U;
      next.trends[i] = weatherTrendHistory[i].observe(next.values[i], next.updated[i],
          next.sources[i], next.epoch, now, window, thresholds[i], ttl);
    }
  }
  displayWeatherSnapshot = next;
  if (weatherMutex && xSemaphoreTake(weatherMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
    sharedWeatherSnapshot = next;
    xSemaphoreGive(weatherMutex);
  }
}

void applyEnvironmentWeather(const WeatherFallback::Resolved &weather, uint32_t now) {
  outdoorClimateInUse.store(weather.outdoorClimate(),std::memory_order_relaxed);
  if(weather.moldEligible)updateMoldRisk(weather.temperature,weather.humidity,now);
  else resetMoldRisk();
  ambientTemperatureC=weather.temperature;relativeHumidityPercent=weather.humidity;
  stationPressureHpa=weather.stationPressure;airPressureHpa=weather.seaPressure;
  dewPointC=weather.dewPoint;
  resolvedClimate=weather;
  updateWeatherTrends(weather, now);
}

void serviceEnvironmentWeather() {
  static uint32_t lastResolve=0;
  const uint32_t now=millis();
  if(lastResolve && now-lastResolve<500)return;
  WeatherFallback::Samples remote;
  if(!weatherMutex || xSemaphoreTake(weatherMutex,pdMS_TO_TICKS(20))!=pdTRUE)return;
  remote=mqttClimate;xSemaphoreGive(weatherMutex);
  lastResolve=now;
  applyEnvironmentWeather(WeatherFallback::resolve(localClimate,remote,now,
      environmentSensorAvailable,mqttWeatherEnabled,observerElevationM,mqttWeatherElevationM),now);
}


uint8_t automaticBrightnessIndex(float lux) {
  if (lux <= lowLuxThreshold) return 0;
  if (lux >= highLuxThreshold) return BRIGHTNESS_LEVEL_COUNT - 1;

  const float normalized = logf(lux / lowLuxThreshold) /
                           logf(highLuxThreshold / lowLuxThreshold);
  const float scaled = normalized * (BRIGHTNESS_LEVEL_COUNT - 1);
  const uint8_t target = constrain(
      static_cast<int>(roundf(scaled)), 0,
      static_cast<int>(BRIGHTNESS_LEVEL_COUNT - 1));

  // Require a little extra movement across a boundary to avoid flickering.
  if (target > brightnessIndex && scaled < brightnessIndex + 0.65f) {
    return brightnessIndex;
  }
  if (target < brightnessIndex && scaled > brightnessIndex - 0.65f) {
    return brightnessIndex;
  }
  return target;
}


void serviceLightSensor() {
  const uint32_t now = millis();
  if (!lightSensorAvailable) {
    if (now - lastLightSensorProbe >= LIGHT_SENSOR_RETRY_MS) findLightSensor();
    return;
  }
  if (now - lastLightSensorRead < LIGHT_SENSOR_INTERVAL_MS) return;
  lastLightSensorRead = now;

  float lux;
  if (!readBh1750(lux)) {
    if (++lightSensorFailures >= LIGHT_SENSOR_FAILURE_LIMIT) {
      lightSensorAvailable = false;
      applyBrightnessIndex(manualBrightnessIndex, false);
      Serial.println("BH1750 stopped responding; using manual brightness");
    }
    return;
  }

  lightSensorFailures = 0;
  filteredLux = isnan(filteredLux) ? lux : filteredLux * 0.8f + lux * 0.2f;
  if (automaticBrightnessEnabled) {
    applyBrightnessIndex(automaticBrightnessIndex(filteredLux), false);
  }
}


void IRAM_ATTR onButtonUpPressed() {
  pendingButtonEvents |= BUTTON_EVENT_UP;
}


void IRAM_ATTR onButtonDownPressed() {
  pendingButtonEvents |= BUTTON_EVENT_DOWN;
}


void handleBrightnessButtons() {
  noInterrupts();
  const uint8_t events = pendingButtonEvents;
  pendingButtonEvents = 0;
  interrupts();

  // Always drain pending edges, including while the buttons are disabled.
#if FLIGHTWALL_HAS_MATRIX
  if (!brightnessButtonsEnabled.load(std::memory_order_relaxed)) return;
#endif
  if (events == 0) return;
  const uint32_t now = millis();

  if (digitalRead(BUTTON_UP_PIN) == LOW &&
      digitalRead(BUTTON_DOWN_PIN) == LOW) {
    lastButtonEvent = now;
    automaticBrightnessEnabled = true;
    buttonSettingsWritePending = true;
    if (lightSensorAvailable && !isnan(filteredLux)) {
      applyBrightnessIndex(automaticBrightnessIndex(filteredLux), false);
      brightnessMessageTitle = uiText("AUTO LICHT", "AUTO LIGHT");
      brightnessMessageValue = "AKTIV";
    } else {
      applyBrightnessIndex(manualBrightnessIndex, false);
      brightnessMessageTitle = uiText("MANUELL", "MANUAL");
      brightnessMessageValue = "SENSOR FEHLT";
    }
    brightnessMessageUntil = now + BRIGHTNESS_MESSAGE_MS;
    return;
  }
  if (now - lastButtonEvent < BUTTON_DEBOUNCE_MS) return;

  lastButtonEvent = now;
  if (automaticBrightnessEnabled) {
    automaticBrightnessEnabled = false;
    manualBrightnessIndex = brightnessIndex;
    buttonSettingsWritePending = true;
  }
  if ((events & BUTTON_EVENT_UP) &&
      manualBrightnessIndex + 1 < BRIGHTNESS_LEVEL_COUNT) {
    ++manualBrightnessIndex;
  } else if ((events & BUTTON_EVENT_DOWN) && manualBrightnessIndex > 0) {
    --manualBrightnessIndex;
  }
  buttonSettingsWritePending = true;
  applyBrightnessIndex(manualBrightnessIndex, true);
}


void setNetworkError(const String &message) {
  if (xSemaphoreTake(flightMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    networkLastError = message;
    xSemaphoreGive(flightMutex);
  }
}


void syncNetworkState() {
  if (xSemaphoreTake(flightMutex, 0) == pdTRUE) {
    const String incomingEmergencyKey = networkFlight.emergency
        ? networkFlight.hex + ":" + networkFlight.squawk : "";
    if (incomingEmergencyKey != displayedEmergencyKey) {
      displayedEmergencyKey = incomingEmergencyKey;
      emergencyPagePending = networkFlight.emergency;
      largeRadarPhase = false;
      currentPageSlot = 0;
      currentPageStarted = 0;
      activeRenderedPage = -1;
      transitionPhase = TransitionPhase::Normal;
      setTransitionPercent(100);
    }
    flight = networkFlight;
    displayTrackingView=networkTrackingView;
    displayedRadarTrailsEnabled = radarTrailsEnabled;
    radarPointCount = min(networkRadarPointCount, RADAR_POINT_LIMIT);
    for (size_t index = 0; index < radarPointCount; ++index)
      radarPoints[index] = networkRadarPoints[index];
#if FLIGHTWALL_HAS_MATRIX
    if (radarTrailStorage) radarTrailStorage->publish(radarPointCount);
#endif
    lastSuccessfulPoll = networkFlight.tracked ? networkTrackingView.seenAt : networkLastSuccessfulPoll;
    lastError = networkLastError;
    xSemaphoreGive(flightMutex);
  }
}


bool connectWiFi(uint32_t timeoutMs) {
  if (WiFi.status() == WL_CONNECTED) return true;
  if (wifiSurvey.busy()) return false;
  operationRevision = applicationRevision;
  WiFi.mode(wifiSetupAccessPointActive ? WIFI_AP_STA : WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(wifiSsid.c_str(), wifiPassword.c_str());

  const uint32_t started = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - started < timeoutMs) {
    { NetworkIoScope io; delay(250); }
    if (networkOperationCancelled() || wifiSurvey.busy()) return false;
  }
  if (WiFi.status() != WL_CONNECTED) {
    setNetworkError("WLAN FEHLER");
    return false;
  }
  Serial.print("Wi-Fi connected: ");
  Serial.println(WiFi.localIP());
  SafeNetwork::configureTime(
      LOCAL_TIME_ZONE, NTP_SERVER_PRIMARY, NTP_SERVER_SECONDARY);
  return true;
}


String httpFailureText(int status) {
  if (WiFi.status() != WL_CONNECTED) return "WLAN GETRENNT";
  switch (status) {
    case -1: return "TCP ABGELEHNT";
    case -2: return "HEADER FEHLER";
    case -3: return "SENDEN FEHLER";
    case -4: return "NICHT VERBUNDEN";
    case -5: return "VERBINDUNG VERLOREN";
    case -6: return "KEIN DATENSTROM";
    case -7: return "KEIN HTTP SERVER";
    case -8: return "SPEICHER FEHLER";
    case -9: return "ENCODING FEHLER";
    case -10: return "SCHREIBFEHLER";
    case -11: return "LESE TIMEOUT";
    case -12: return "TCP TIMEOUT";
    default: return "HTTP FEHLER " + String(status);
  }
}


String adsbFiUrl() {
  // adsb.fi expects nautical miles. Include the complete rectangular radar
  // viewport when enabled; selection still uses the configured circular
  // radius and the doubled radius for specials.
  const float requiredKm = max(
      radarDataCollectionEnabled()
          ? radarCoverageRadiusKm() : displayRadiusKm * 2.0F,
      18.52F);
  const uint16_t radiusNm = constrain(
      static_cast<uint16_t>(ceilf(requiredKm / 1.852F)),
      static_cast<uint16_t>(10), static_cast<uint16_t>(250));
  return String(ADSB_FI_BASE_URL) + "/lat/" + String(siteLatitude, 6) +
         "/lon/" + String(siteLongitude, 6) + "/dist/" + String(radiusNm);
}


String adsbUrlForSource(uint8_t source) {
  if (source == 2) return adsbFiUrl();
  return source == 1 ? adsbUrl2 : adsbUrl1;
}


bool adsbSourceConfigured(uint8_t source) {
  return source == 2 || (source == 1 ? adsbUrl2.length() : adsbUrl1.length());
}


String adsbSourceName(uint8_t source) {
  if (source == 2) return "adsb.fi";
  return String(uiText("Quelle ", "Source ")) + String(source + 1);
}


String activeAdsbUrl() {
  return adsbUrlForSource(currentAdsbSource);
}


String activeAdsbSourceName() {
  return adsbSourceName(currentAdsbSource);
}


String airlineCode(const String &callsign) {
  if (isSecuriteCivileCallsign(callsign)) return "FRU";
  if (isRegistrationCallsign(callsign.c_str())) return "";
  if (isGermanAirforceCallsign(callsign)) return "GAF";
  if (isMilitaryCallsign(callsign)) return "";
  if (callsign.startsWith("BPO")) return "BPO";
  if (callsign.length() < 4) return "";
  if (!isAlpha(callsign[0]) || !isAlpha(callsign[1]) ||
      !isAlpha(callsign[2])) return "";
  for (size_t index = 3; index < callsign.length(); ++index) {
    if (isDigit(callsign[index])) return callsign.substring(0, 3);
  }
  return "";
}


String resolvedAirlineCode(const String& callsign, const String& routeAirlineCode) {
  const String code = airlineCode(callsign);
  if (code.length()) return code;
  // Known military missions must not regain a civil operator from route data.
  if (isMilitaryCallsign(callsign)) return "";
  String fallback = routeAirlineCode;
  fallback.trim();
  fallback.toUpperCase();
  return fallback == "UNKNOWN" ? String("") : fallback;
}


String specialTypeDisplayName(String specialType) {
  String category = specialType;
  category.toUpperCase();
  if (category.indexOf("BUNDESPOLIZEI") >= 0) return "Bundespolizei";
  if (category.indexOf("AIRFORCE") >= 0) return "German Airforce";
  if (category.indexOf("MILIT") >= 0) return "Military";
  if (category.indexOf("POLICE") >= 0 ||
      category.indexOf("POLIZEI") >= 0) return "Police";
  if (category.indexOf("GOVERNMENT") >= 0 ||
      category.indexOf("REGIERUNG") >= 0) return "Government";
  if (category.indexOf("HELICOPTER") >= 0 ||
      category.indexOf("HUBSCHRAUBER") >= 0) return "Helicopter";
  if (category.indexOf("AIRSHIP") >= 0 ||
      category.indexOf("LUFTSCHIFF") >= 0 ||
      category.indexOf("SHIP") >= 0) return "Airship";
  if (category.indexOf("A380") >= 0) return "A380";
  return specialType;
}


String verticalMotion(const Aircraft &aircraft) {
  if (aircraft.onGround) {
    if (!aircraft.hasSpeed) return "am Boden";
    return aircraftIsStanding(aircraft) ? "steht" : "rollt";
  }
  if (!aircraft.hasVerticalRate) return "unbekannt";
  if (aircraft.verticalRateFpm > 64) return "steigt";
  if (aircraft.verticalRateFpm < -64) return "sinkt";
  return "haelt";
}


bool isEmergencyStatisticCategory(SpecialStatisticCategory category) {
  return category == SpecialStatisticCategory::Emergency7500 ||
         category == SpecialStatisticCategory::Emergency7600 ||
         category == SpecialStatisticCategory::Emergency7700;
}


uint8_t specialStatisticPriority(SpecialStatisticCategory category) {
  if (isEmergencyStatisticCategory(category)) return 0;
  switch (category) {
    case SpecialStatisticCategory::GermanAirforce: return 1;
    case SpecialStatisticCategory::FederalPolice: return 2;
    case SpecialStatisticCategory::Police: return 3;
    case SpecialStatisticCategory::Military: return 4;
    case SpecialStatisticCategory::Government: return 5;
    case SpecialStatisticCategory::Helicopter: return 6;
    case SpecialStatisticCategory::Airship: return 7;
    case SpecialStatisticCategory::A380: return 8;
    default: return 9;
  }
}


bool specialStatisticCategory(const Aircraft &aircraft,
                              SpecialStatisticCategory &category) {
  if (aircraft.emergency) {
    if (aircraft.squawk == "7500")
      category = SpecialStatisticCategory::Emergency7500;
    else if (aircraft.squawk == "7600")
      category = SpecialStatisticCategory::Emergency7600;
    else if (aircraft.squawk == "7700")
      category = SpecialStatisticCategory::Emergency7700;
    else
      return false;
    return true;
  }
  if (aircraft.specialTypes.empty()) return false;

  String specialType = aircraft.specialTypes.front();
  specialType.toUpperCase();
  if (specialType.indexOf("AIRFORCE") >= 0)
    category = SpecialStatisticCategory::GermanAirforce;
  else if (specialType.indexOf("BUNDESPOLIZEI") >= 0)
    category = SpecialStatisticCategory::FederalPolice;
  else if (specialType.indexOf("POLICE") >= 0 ||
           specialType.indexOf("POLIZEI") >= 0)
    category = SpecialStatisticCategory::Police;
  else if (specialType.indexOf("MILIT") >= 0)
    category = SpecialStatisticCategory::Military;
  else if (specialType.indexOf("GOVERNMENT") >= 0 ||
           specialType.indexOf("REGIERUNG") >= 0)
    category = SpecialStatisticCategory::Government;
  else if (specialType.indexOf("HELICOPTER") >= 0 ||
           specialType.indexOf("HUBSCHRAUBER") >= 0)
    category = SpecialStatisticCategory::Helicopter;
  else if (specialType.indexOf("AIRSHIP") >= 0 ||
           specialType.indexOf("LUFTSCHIFF") >= 0 ||
           specialType.indexOf("SHIP") >= 0)
    category = SpecialStatisticCategory::Airship;
  else if (specialType.indexOf("A380") >= 0)
    category = SpecialStatisticCategory::A380;
  else
    category = SpecialStatisticCategory::Other;
  return true;
}


String specialCategoryName(const Aircraft &aircraft) {
  if (aircraft.emergency) return emergencyMeaning(aircraft.squawk);
  if (!aircraft.specialTypes.empty())
    return specialTypeDisplayName(aircraft.specialTypes.front());
  return uiText("Sonstige", "Other");
}


void updateSpecialChronicleObservation(const Aircraft &aircraft) {
  if (!statisticsTablesReady()) return;
  const uint64_t identity = aircraftIdentity(aircraft);
  if (!identity || aircraft.flight.startsWith("TEST")) return;
  size_t index = 0;
  for (; index < specialChronicleCount; ++index) {
    if (specialChronicle[index].identity == identity) break;
  }
  if (index == specialChronicleCount) {
    if (specialChronicleCount >= SPECIAL_CHRONICLE_LIMIT) {
      specialChronicleLimitReached = true;
      return;
    }
  }
  const bool newEntry = index == specialChronicleCount;
  const PsramTextTransaction transaction;
  SpecialChronicleEntry entry = specialChronicle[index];
  if (newEntry) { entry.identity = identity; entry.firstSeen = time(nullptr); }
  entry.lastSeen = time(nullptr);
  if (aircraft.hex.length()) entry.hex = aircraft.hex;
  if (aircraft.flight.length()) entry.flight = aircraft.flight;
  if (aircraft.type.length()) entry.type = aircraft.type;
  if (aircraft.description.length()) entry.typeDescription = aircraft.description;
  entry.specialType = specialCategoryName(aircraft);
  if (aircraft.squawk.length()) entry.squawk = aircraft.squawk;
  if (aircraft.hasPosition &&
      (isnan(entry.minimumDistanceKm) ||
       aircraft.distanceKm < entry.minimumDistanceKm))
    entry.minimumDistanceKm = aircraft.distanceKm;
  if (aircraft.hasCpa &&
      (isnan(entry.minimumCpaKm) || aircraft.cpaKm < entry.minimumCpaKm))
    entry.minimumCpaKm = aircraft.cpaKm;
  if (!transaction.succeeded()) return;
  specialChronicle[index] = std::move(entry);
  if (newEntry) ++specialChronicleCount;
}


String aircraftSelectionReason(const Aircraft &selected,
                               const std::vector<Aircraft> &aircraft,
                               const ProcessingConfig &config,
                               size_t emergencyCount,
                               size_t emergencyIndex) {
  if (selected.emergency) {
    String reason = uiText("Transpondernotfall ", "Transponder emergency ") +
                    selected.squawk +
                    uiText(" – höchste Priorität", " – highest priority");
    if (emergencyCount > 1)
      reason += " (" + String(emergencyIndex + 1) + "/" +
                String(emergencyCount) + ")";
    return reason;
  }

  size_t eligibleAirborne = 0;
  size_t eligibleTaxiing = 0;
  for (const Aircraft &candidate : aircraft) {
    if (!candidate.hasPosition || candidate.emergency) continue;
    if (config.hideSportAircraft && candidate.sportAircraft &&
        candidate.specialTypes.empty()) continue;
    const float radius = candidate.specialTypes.empty()
                             ? config.radiusKm : config.radiusKm * 2.0f;
    if (candidate.distanceKm > radius) continue;
    if (candidate.onGround) {
      if (aircraftIsTaxiing(candidate)) ++eligibleTaxiing;
    } else {
      ++eligibleAirborne;
    }
  }
  if (selected.onGround) {
    String reason = uiText(
        "Rollendes Flugzeug – kein geeignetes fliegendes Flugzeug im Radius",
        "Taxiing aircraft – no eligible airborne aircraft within radius");
    if (eligibleTaxiing > 1)
      reason += uiText(" · nächstes von ", " · nearest of ") +
                String(eligibleTaxiing);
    return reason;
  }
  const bool special = !selected.specialTypes.empty();
  if (special && selected.distanceKm > config.radiusKm) {
    return uiText("Nächstes Special im doppelten Radius: ",
                  "Nearest special within double radius: ") +
           specialCategoryName(selected);
  }
  String reason = uiText("Geringste Entfernung", "Shortest distance");
  if (eligibleAirborne > 1)
    reason += uiText(" unter ", " among ") + String(eligibleAirborne) +
              uiText(" geeigneten Flugzeugen", " eligible aircraft");
  if (special)
    reason += " · " + specialCategoryName(selected);
  return reason;
}


void markSpecialChronicleDisplayed(const Aircraft &selected,
                                   const FlightData &shown) {
  if (!statisticsTablesReady()) return;
  const uint64_t identity = aircraftIdentity(selected);
  for (size_t index = 0; index < specialChronicleCount; ++index) {
    if (specialChronicle[index].identity != identity) continue;
    const PsramTextTransaction transaction;
    SpecialChronicleEntry entry = specialChronicle[index];
    entry.displayed = true;
    entry.selectionReason = shown.selectionReason;
    if (shown.routeCodes.length()) entry.routeCodes = shown.routeCodes;
    if (!isnan(shown.cpaKm) &&
        (isnan(entry.minimumCpaKm) || shown.cpaKm < entry.minimumCpaKm))
      entry.minimumCpaKm = shown.cpaKm;
    if (transaction.succeeded()) specialChronicle[index] = std::move(entry);
    return;
  }
}


uint64_t specialAircraftIdentity(const Aircraft &aircraft) {
  return aircraftIdentity(aircraft);
}


void updateSpecialAircraftStatistics(const std::vector<Aircraft> &aircraft) {
  if (!statisticsTablesReady()) return;
  for (const Aircraft &candidate : aircraft) {
    SpecialStatisticCategory category;
    if (!specialStatisticCategory(candidate, category)) continue;
    updateSpecialChronicleObservation(candidate);
    const uint64_t identity = specialAircraftIdentity(candidate);
    if (!identity) continue;

    size_t index = 0;
    for (; index < seenSpecialAircraftCount; ++index) {
      if (seenSpecialAircraft[index].identity == identity) break;
    }
    if (index < seenSpecialAircraftCount) {
      const SpecialStatisticCategory previous =
          seenSpecialAircraft[index].category;
      const bool emergencyChanged = isEmergencyStatisticCategory(category) &&
                                    category != previous;
      const bool moreSpecific = !isEmergencyStatisticCategory(previous) &&
          specialStatisticPriority(category) < specialStatisticPriority(previous);
      if (emergencyChanged || moreSpecific) {
        --specialAircraftCounts[static_cast<size_t>(previous)];
        ++specialAircraftCounts[static_cast<size_t>(category)];
        seenSpecialAircraft[index].category = category;
      }
      continue;
    }

    if (seenSpecialAircraftCount >= SPECIAL_AIRCRAFT_TRACKING_LIMIT) {
      specialAircraftTrackingLimitReached = true;
      continue;
    }
    seenSpecialAircraft[seenSpecialAircraftCount].identity = identity;
    seenSpecialAircraft[seenSpecialAircraftCount].category = category;
    ++seenSpecialAircraftCount;
    ++specialAircraftCounts[static_cast<size_t>(category)];
  }
}


uint32_t specialAircraftCount(SpecialStatisticCategory category) {
  return specialAircraftCounts[static_cast<size_t>(category)];
}


uint32_t statisticsDateKey(const struct tm &localClock) {
  return static_cast<uint32_t>(localClock.tm_year + 1900) * 10000UL +
         static_cast<uint32_t>(localClock.tm_mon + 1) * 100UL +
         static_cast<uint32_t>(localClock.tm_mday);
}


void resetDailyJournal() {
  for (size_t index = 0; index < dailyJournalCount; ++index)
    dailyJournal[index] = {};
  dailyJournalCount = 0;
  dailyJournalLimitReached = false;
}


void resetSpecialChronicle() {
  for (size_t index = 0; index < specialChronicleCount; ++index)
    specialChronicle[index] = {};
  specialChronicleCount = 0;
  specialChronicleLimitReached = false;
}


void updateDailyJournal(const Aircraft &selected, const FlightData &shown) {
  if (!statisticsTablesReady()) return;
  const uint64_t identity = aircraftIdentity(selected);
  if (!identity || selected.flight.startsWith("TEST")) return;

  size_t index = 0;
  for (; index < dailyJournalCount; ++index) {
    if (dailyJournal[index].identity == identity) break;
  }
  if (index == dailyJournalCount) {
    if (dailyJournalCount >= DAILY_JOURNAL_LIMIT) {
      dailyJournalLimitReached = true;
      return;
    }
  }

  const bool newEntry = index == dailyJournalCount;
  const PsramTextTransaction transaction;
  DailyJournalEntry entry = dailyJournal[index];
  if (newEntry) { entry.identity = identity; entry.firstSeen = time(nullptr); }
  entry.lastSeen = time(nullptr);
  if (shown.hex.length()) entry.hex = shown.hex;
  if (shown.flight.length()) entry.flight = shown.flight;
  if (shown.airline.length()) entry.airline = shown.airline;
  if (shown.type.length()) entry.type = shown.type;
  if (shown.typeDescription.length()) entry.typeDescription = shown.typeDescription;
  if (shown.specialType.length()) entry.specialType = shown.specialType;
  if (shown.squawk.length()) entry.squawk = shown.squawk;
  if (shown.routeCodes.length()) entry.routeCodes = shown.routeCodes;
  if (shown.routeNames.length()) entry.routeNames = shown.routeNames;
  if (shown.selectionReason.length())
    entry.selectionReason = shown.selectionReason;
  if (!isnan(shown.distanceKm) &&
      (isnan(entry.minimumDistanceKm) || shown.distanceKm < entry.minimumDistanceKm))
    entry.minimumDistanceKm = shown.distanceKm;
  if (!isnan(shown.cpaKm) &&
      (isnan(entry.minimumCpaKm) || shown.cpaKm < entry.minimumCpaKm))
    entry.minimumCpaKm = shown.cpaKm;
  if (!isnan(shown.altitudeFt)) entry.altitudeFt = shown.altitudeFt;
  if (!transaction.succeeded()) return;
  dailyJournal[index] = std::move(entry);
  if (newEntry) ++dailyJournalCount;
}


String journalClassification(const DailyJournalEntry &entry) {
  if (isEmergencySquawk(entry.squawk)) return emergencyMeaning(entry.squawk);
  if (entry.specialType.length()) return specialTypeDisplayName(entry.specialType);
  return uiText("Normal", "Normal");
}


String journalTimeText(time_t timestamp, bool includeDate = false) {
  if (timestamp <= 0) return "-";
  struct tm localClock;
  localtime_r(&timestamp, &localClock);
  char text[24];
  strftime(text, sizeof(text), includeDate ? "%Y-%m-%d %H:%M:%S" : "%H:%M:%S",
           &localClock);
  return String(text);
}


void resetDailyAircraftStatistics(const struct tm &localClock) {
  seenAircraftCount = 0;
  aircraftTrackingLimitReached = false;
  seenSpecialAircraftCount = 0;
  specialAircraftTrackingLimitReached = false;
  for (size_t index = 0;
       index < static_cast<size_t>(SpecialStatisticCategory::Count); ++index)
    specialAircraftCounts[index] = 0;
  resetDailyJournal();
  resetSpecialChronicle();
  dailyStatisticsDate = statisticsDateKey(localClock);
  dailyStatisticsStarted = time(nullptr);
  Serial.println("Daily aircraft statistics reset");
}


void serviceDailyAircraftStatistics() {
  static uint32_t lastCheck = 0;
  const uint32_t nowMs = millis();
  if (lastCheck && nowMs - lastCheck < 1000) return;
  lastCheck = nowMs;

  struct tm localClock;
  if (!readLocalClock(localClock)) return;
  const uint32_t date = statisticsDateKey(localClock);
  if (!dailyStatisticsDate) {
    dailyStatisticsDate = date;
    dailyStatisticsStarted = time(nullptr) - nowMs / 1000;
  } else if (date != dailyStatisticsDate) {
    resetDailyAircraftStatistics(localClock);
  }
}


void updateObservedAircraftStatistics(
    const std::vector<uint64_t> &identities) {
  if (!statisticsTablesReady()) return;
  for (const uint64_t identity : identities) {
    if (!identity) continue;
    size_t index = 0;
    for (; index < seenAircraftCount; ++index) {
      if (seenAircraft[index] == identity) break;
    }
    if (index < seenAircraftCount) continue;
    if (seenAircraftCount >= OBSERVED_AIRCRAFT_TRACKING_LIMIT) {
      aircraftTrackingLimitReached = true;
      continue;
    }
    seenAircraft[seenAircraftCount++] = identity;
  }
}


String dailyStatisticsStartedText() {
  if (!dailyStatisticsStarted)
    return uiText("Neustart / warte auf NTP", "restart / waiting for NTP");
  struct tm localClock;
  localtime_r(&dailyStatisticsStarted, &localClock);
  char text[24];
  strftime(text, sizeof(text), "%d.%m.%Y %H:%M", &localClock);
  return String(text);
}


void appendEmergencyTestAircraft(AdsbResult &result) {
  if (!emergencyTestCount ||
      static_cast<int32_t>(emergencyTestUntil - millis()) <= 0) {
    emergencyTestCount = 0;
    emergencyTestCode = "";
    return;
  }
  for (uint8_t index = 0; index < emergencyTestCount; ++index) {
    Aircraft test;
    test.hex = "TEST" + String(index + 1);
    test.flight = "TEST" + String(index + 1);
    test.type = "A320";
    test.airline = "Notfalltest";
    test.squawk = emergencyTestCode;
    test.emergency = true;
    test.hasPosition = true;
    test.latitude = siteLatitude + 0.03 * (index + 1);
    test.longitude = siteLongitude + 0.02 * (index + 1);
    test.distanceKm = distanceKm(siteLatitude, siteLongitude,
                                 test.latitude, test.longitude);
    test.bearing = bearingDegrees(siteLatitude, siteLongitude,
                                  test.latitude, test.longitude);
    test.direction = compassDirection(test.bearing);
    test.hasAltitude = true;
    test.altitudeFt = 12000 + index * 1000;
    test.hasSpeed = true;
    test.speedKn = 320;
    result.candidates.push_back(test);
  }
}


RouteContext routeContextForAircraft(const Aircraft &selected) {
  RouteContext routeContext;
  routeContext.hasPosition = true;
  routeContext.latitude = selected.hasPosition
                              ? selected.latitude : siteLatitude;
  routeContext.longitude = selected.hasPosition
                               ? selected.longitude : siteLongitude;
  routeContext.hasAltitude = selected.hasAltitude;
  routeContext.altitudeFt = selected.altitudeFt;
  routeContext.hasTrack = selected.hasTrack;
  routeContext.trackDegrees = selected.track;
  routeContext.hasVerticalRate = selected.hasVerticalRate;
  routeContext.verticalRateFpm = selected.verticalRateFpm;
  return routeContext;
}


RouteContext routeContextForPrefetch(const RoutePrefetch::Target &target) {
  RouteContext context;
  context.hasPosition=true;context.latitude=target.latitude;context.longitude=target.longitude;
  context.hasAltitude=target.hasAltitude;context.altitudeFt=target.altitudeFt;
  context.hasTrack=target.hasTrack;context.trackDegrees=target.track;
  context.hasVerticalRate=target.hasVerticalRate;context.verticalRateFpm=target.verticalRateFpm;
  return context;
}

// Accessed under applicationStateMutex; the matrix receives a POD snapshot.
TrackingNavigation::Values currentTrackingNavigation() {
  if(!flightTracker.seen()||!trackedAircraft.available())return {};
  return trackingNavigationCache.get(trackedAircraft[0],siteLatitude,siteLongitude,viewHeading);
}
TrackingDestination::Value currentTrackingDestination() {
  TrackingDestination::Value result;
  if(!flightTracker.fresh(millis()))return result;
  if(xSemaphoreTake(flightMutex,pdMS_TO_TICKS(100))==pdTRUE){
    result=TrackingDestination::resolve(flightTracker.callsign(),flightTracker.hex(),
        networkFlight.flight.c_str(),networkFlight.hex.c_str(),networkFlight.tracked,
        networkFlight.available,networkFlight.routeCodes.c_str(),networkFlight.origin.c_str(),
        networkFlight.destination.c_str(),networkFlight.destinationName.c_str());
    xSemaphoreGive(flightMutex);
  }
  return result;
}
void publishTrackingView() {
  TrackingView view;
  const uint32_t now=millis();view.active=flightTracker.active(now);view.seen=flightTracker.seen();
  view.seenAt=flightTracker.seenAt();view.phase=flightTracker.phase(now);
  snprintf(view.callsign,sizeof(view.callsign),"%s",flightTracker.callsign());
  if(flightTracker.fresh(now)){view.navigation=currentTrackingNavigation();view.destination=currentTrackingDestination();}
  view.place=trackingPlace;snprintf(view.airport,sizeof(view.airport),"%s",trackingAirport);
  if(xSemaphoreTake(flightMutex,pdMS_TO_TICKS(100))==pdTRUE){networkTrackingView=view;xSemaphoreGive(flightMutex);}
}
void stopFlightTracking() {
  flightTracker.stop();publishTrackingView();
  if(xSemaphoreTake(flightMutex,pdMS_TO_TICKS(100))==pdTRUE){if(networkFlight.tracked)networkFlight={};xSemaphoreGive(flightMutex);}
  pollRequested=true;
}
bool acceptTrackedAircraft(const Aircraft &a,bool local,uint32_t feedEpoch) {
  const uint32_t now=millis();const time_t utc=time(nullptr);
  // Old snapshots must not manufacture a new observation after a connection gap.
  if(!a.hasPosition || !feedEpoch || (utc>1700000000 && (double(utc)-feedEpoch>45 || double(feedEpoch)-utc>60)))return false;
  FlightTracking::Sample sample;
  sample.latitude=a.latitude;sample.longitude=a.longitude;sample.positionEpoch=a.positionEpoch;
  const uint32_t reference=utc>1700000000?uint32_t(utc):feedEpoch;
  if(a.positionEpoch && reference>a.positionEpoch)sample.positionAgeMs=min(60000U,(reference-a.positionEpoch)*1000U);
  sample.groundKnown=a.groundKnown;sample.onGround=a.onGround;
  if(a.hasAltitude)sample.altitudeFt=a.altitudeFt;
  if(a.hasSpeed)sample.speedKn=a.speedKn;
  if(a.hasVerticalRate)sample.verticalFpm=a.verticalRateFpm;
  if(a.hasAltitude && a.altitudeFt<12000){
    float nearest=40;
    for(size_t i=0;i<airportCoordinateCount();++i){
      const char*code=airportCoordinateCodeAt(i);AirportCoordinates c;
      if(!airportCoordinates(code,c))continue;
      const float d=distanceKm(a.latitude,a.longitude,c.latitude,c.longitude);
      if(d<nearest){nearest=d;sample.airportKm=d;sample.airportElevationFt=c.hasElevation?c.elevationFt:NAN;snprintf(sample.airport,sizeof(sample.airport),"%s",code);}
    }
  }
  if(!trackedAircraft.available() || !flightTracker.observe(a.flight.c_str(),a.hex.c_str(),sample,now))return false;
  trackedAircraft[0]=a;trackingPlace=FlightRegions::locate(a.latitude,a.longitude,uiEnglish);
  snprintf(trackingAirport,sizeof(trackingAirport),"%s",sample.airport);
  trackingSource=local?"area":"adsb.fi callsign";trackingError="";
  if(local)trackingLocalSeen=now;
  publishTrackingView();return true;
}
bool acceptTrackingResult(const AdsbResult &result,bool local) {
  if(!flightTracker.hex()[0] && result.tracked.size()>1 && result.tracked[0].hex!=result.tracked[1].hex){
    trackingError=uiText("Mehrere Flugzeuge mit gleichem Rufzeichen; Auswahl nicht eindeutig","Multiple aircraft share this callsign; selection is ambiguous");return false;
  }
  for(const auto&a:result.tracked)if(acceptTrackedAircraft(a,local,result.feedTimestamp))return true;
  return false;
}
// Global target lookup uses exactly the same peer slot and HTTP-429 pause as
// area requests. It replaces a slot rather than adding an independent timer.
void serviceFlightTracking() {
  const uint32_t now=millis();
  if(flightTracker.expire(now)){stopFlightTracking();return;}
  if(!flightTracker.active(now)||!trackedAircraft.available())return;
  publishTrackingView();
  if((trackingLocalSeen && now-trackingLocalSeen<15000) ||
      (trackingLastQuery && now-trackingLastQuery<30000) || !AdsbPeerPacing::acquire())return;
  operationRevision=applicationRevision;trackingLastQuery=now;
  String query=flightTracker.callsign();
  // Numeric airline callsigns may differ only by leading zeroes.
  if(trackingAlternate && query.length()>4){
    String canonical=query.substring(0,3);size_t i=3;
    while(i+1<query.length()&&query[i]=='0')++i;
    canonical+=query.substring(i);
    if(routeCallsignMatches(query.c_str(),canonical.c_str()))query=canonical;
  }
  trackingAlternate=!trackingAlternate;
  ProcessingConfig config;config.latitude=siteLatitude;config.longitude=siteLongitude;
  config.trackedCallsign=flightTracker.callsign();config.candidateRadiusKm=40050;
  AdsbClient target(String("https://opendata.adsb.fi/api/v2/callsign/")+query);
  AdsbResult result;
  {NetworkPhaseScope phase(NetworkPhase::Adsb);result=target.fetch(config);}
  if(networkOperationCancelled())return;
  trackingHttp=result.httpStatus;
  if(result.httpStatus==429)AdsbPeerPacing::limited(result.retryAfterSeconds);
  else if(result.ok)AdsbPeerPacing::success();
  if(result.httpResponded)networkRecovery.progress();
  trackingError=result.ok?String(""):result.error;
  acceptTrackingResult(result,false);
  // Publish a fresh target even if the configured area feed is unavailable.
  // Never replace an active emergency with an ordinary tracked aircraft.
  if(flightTracker.fresh(millis()) && xSemaphoreTake(flightMutex,pdMS_TO_TICKS(100))==pdTRUE){
    if(!networkFlight.emergency){
      const Aircraft&a=trackedAircraft[0];
      const auto nav=currentTrackingNavigation();
      if(networkFlight.hex!=a.hex)networkFlight={};
      networkFlight.available=true;networkFlight.tracked=true;networkFlight.emergency=a.emergency;
      networkFlight.flight=a.flight;networkFlight.hex=a.hex;networkFlight.squawk=a.squawk;
      networkFlight.hasPosition=a.hasPosition;networkFlight.onGround=a.onGround;
      networkFlight.type=a.type;networkFlight.typeDescription=a.description;networkFlight.airline=a.airline;
      networkFlight.specialType=a.specialTypes.empty()?String(""):a.specialTypes.front();
      networkFlight.distanceKm=nav.distanceKm;networkFlight.altitudeFt=a.hasAltitude?a.altitudeFt:NAN;
      networkFlight.speedKmh=a.hasSpeed?a.speedKn*1.852f:NAN;networkFlight.verticalRateFpm=a.hasVerticalRate?a.verticalRateFpm:NAN;
      networkFlight.bearing=nav.bearing;networkFlight.relativeBearing=nav.relative;networkFlight.courseDegrees=nav.course;networkFlight.direction=TrackingNavigation::compass(nav.bearing,uiEnglish);
      networkFlight.cpaKm=a.hasCpa?a.cpaKm:NAN;networkFlight.cpaMinutes=a.hasCpaMinutes?a.cpaMinutes:NAN;
      networkFlight.cpaReferenceMs=flightTracker.seenAt();networkFlight.motion=a.motion;
      networkFlight.verticalMotion=verticalMotion(a);networkFlight.selectionReason=uiText("Flugverfolgung","Flight tracking");
    }
    xSemaphoreGive(flightMutex);
  }
}

bool fetchLocalFlight() {
  operationRevision = applicationRevision;
  adsbPollDeferred=false; adsbDeferredMs=5000;
  if (WiFi.status() != WL_CONNECTED) {
    lastAdsbError = "WLAN GETRENNT";
    setNetworkError("WLAN GETRENNT");
    Serial.println("ADS-B: Wi-Fi is disconnected");
    return false;
  }

  ProcessingConfig config;
  config.trackedCallsign=flightTracker.active(millis())?flightTracker.callsign():nullptr;
  config.latitude = siteLatitude;
  config.longitude = siteLongitude;
  config.maxPositionAgeSeconds = 15.0f;
  config.radiusKm = displayRadiusKm;
  config.candidateRadiusKm = radarDataCollectionEnabled()
                                 ? radarCoverageRadiusKm()
                                 : displayRadiusKm * 2.0F;
  config.hideSportAircraft = hideSportAircraft;
  config.maximumAltitudeFt = altitudeFilterEnabled ? maximumAltitudeFt : 0;
  const bool manualRouteActive = manualNetworkJob.running &&
      manualNetworkJob.kind == ManualJobKind::Route;
  config.routePrefetch=routesEnabled&&!manualRouteActive;
  if (!manualRouteActive)
    routeClient.configure(routesEnabled, routeUrl, adsbDbFallbackEnabled);

  AdsbResult result;
  uint8_t attemptedSource = currentAdsbSource;
  const uint32_t fetchStarted = millis();
  if (automaticAdsbFailover && currentAdsbSource != activeAdsbSource &&
      fetchStarted - lastPreferredAdsbProbe >= ADSB_PREFERRED_RETRY_MS) {
    attemptedSource = activeAdsbSource;

  }
  bool allTransportFailed = true,anyAttempt=false,anyDeferred=false,slotOnlyWait=false;
  auto fetchSource = [&](uint8_t source) {
    if (source==2 && !AdsbPeerPacing::acquire()) {
      AdsbResult waiting;waiting.deferred=true;
      const auto pacing=AdsbPeerPacing::snapshot();
      slotOnlyWait=pacing.wait!=AdsbPacing::Wait::RateLimit;
      waiting.error=pacing.wait==AdsbPacing::Wait::RateLimit
          ? "adsb.fi: Pause nach HTTP 429" : "adsb.fi: wartet auf Abfragezeitfenster";
      anyDeferred=true;adsbDeferredMs=min(adsbDeferredMs,max(50U,pacing.waitMs));
      return waiting;
    }
    const auto &prior=adsbSourceDiagnostics[source];
    const uint32_t sinceStart=uint32_t(millis()-prior.lastAttemptMs)+prior.durationMs;
    if(source!=2 && prior.attempts && sinceStart<POLL_INTERVAL_MS){
      AdsbResult waiting;waiting.deferred=true;anyDeferred=true;
      adsbDeferredMs=min(adsbDeferredMs,max(50U,POLL_INTERVAL_MS-sinceStart));
      waiting.error=prior.accepted?String("ADS-B: wartet auf lokalen Abfragetakt"):String(prior.lastError);return waiting;
    }
    anyAttempt=true;lastAdsbAttempt=millis();
    if(source==activeAdsbSource && currentAdsbSource!=activeAdsbSource)lastPreferredAdsbProbe=millis();
    adsbClient.setUrl(adsbUrlForSource(source));
    NetworkPhaseScope phase(NetworkPhase::Adsb);
    const uint32_t started=millis();
    AdsbResult fetched = adsbClient.fetch(config);
    if (networkOperationCancelled()) return fetched;
    if(source==2){
      if(fetched.httpStatus==429)AdsbPeerPacing::limited(fetched.retryAfterSeconds);
      else if(fetched.ok)AdsbPeerPacing::success();
    }
    allTransportFailed = allTransportFailed && fetched.transportFailed;
    if (fetched.httpResponded) networkRecovery.progress();
    const bool rejected = fetched.ok && !AdsbSourcePolicy::usable(
        source==activeAdsbSource, source==2, fetched.coverage);
    if (rejected) {
      fetched.ok=false;
      fetched.error=fetched.coverage.freshPositions
          ? "Ersatzquelle verworfen: keine frische Position im Radar-Erfassungsbereich"
          : "Ersatzquelle verworfen: geografische Abdeckung nicht nachweisbar";
    }
    adsbSourceDiagnostics[source].finish(millis(),millis()-started,fetched.httpStatus,
        fetched.ok,rejected,fetched.error.c_str(),fetched.coverage,
        config.latitude,config.longitude,config.candidateRadiusKm);
    return fetched;
  };
  result = fetchSource(attemptedSource);
  if (networkOperationCancelled()) return false;
  if(result.deferred && ((attemptedSource!=2 && adsbSourceDiagnostics[attemptedSource].accepted) || (attemptedSource==2 && slotOnlyWait && currentAdsbSource==2))){adsbPollDeferred=true;return false;}
  uint8_t successfulSource = attemptedSource;
  if (!result.ok && automaticAdsbFailover) {
    const uint8_t alternatives[] = {activeAdsbSource, 0, 1, 2};
    bool attempted[3] = {};
    attempted[attemptedSource] = true;
    String combinedError = adsbSourceName(attemptedSource) + ": " + result.error;
    for (uint8_t alternative : alternatives) {
      if (alternative > 2 || attempted[alternative] ||
          !adsbSourceConfigured(alternative)) continue;
      attempted[alternative] = true;
      AdsbResult fallback = fetchSource(alternative);
      if (networkOperationCancelled()) return false;
      if (fallback.ok) {
        result = std::move(fallback);
        successfulSource = alternative;
        break;
      }
      combinedError += " / " + adsbSourceName(alternative) + ": " +
                       fallback.error;
      result.error = combinedError;
    }
  }
  adsbPollDeferred=anyDeferred;
  if(adsbPollDeferred && !anyAttempt)return false;
  if (anyAttempt && allTransportFailed) networkRecovery.transportFailure(millis());
  if (result.ok) {
    if (successfulSource != activeAdsbSource) {
      if (!adsbFailoverSince) adsbFailoverSince = millis();
    } else {
      adsbFailoverSince = 0;
    }
    currentAdsbSource = successfulSource;
  }
  lastReceivedAircraft = result.receivedAircraft;
  lastCandidateAircraft = result.candidates.size();
  lastFeedTimestamp = result.feedTimestamp;
  if (result.ok) {
    updateObservedAircraftStatistics(result.observedAircraftIdentities);
    updateSpecialAircraftStatistics(result.candidates);
  }
  appendEmergencyTestAircraft(result);
  if (!result.ok && emergencyTestCount) {
    result.ok = true;
    result.error = "";
  }
  if (!result.ok) {
    lastAdsbError = result.error.length() ? result.error : "ADS-B FEHLER";
    setNetworkError(result.error.length() ? result.error : "ADS-B FEHLER");
    Serial.printf("ADS-B error: %s\r\n", result.error.c_str());
    return false;
  }
  acceptTrackingResult(result,true);
  for (const Aircraft &aircraft : result.candidates)
    routeClient.refreshPending(aircraft.flight, routeContextForAircraft(aircraft));
  for(size_t i=0;i<result.routeTargets.count;++i) {
    const auto &target=result.routeTargets.entries[i];
    routeClient.refreshPending(target.callsign,routeContextForPrefetch(target));
  }
  {
    NetworkPhaseScope phase(NetworkPhase::Route);
    routeClient.processPending();
    if (networkOperationCancelled()) return false;
  }
  FlightData next;
  Aircraft selected;
  size_t emergencyCount = 0;
  size_t emergencyIndex = 0;
  const uint32_t now = millis();
  const bool advanceEmergency = selectedEmergencyHex.length() &&
      networkFlight.emergencyCount > 1 && emergencySelectionStarted &&
      now - emergencySelectionStarted >= EMERGENCY_ROTATION_MS;
  const String previousEmergencyHex = selectedEmergencyHex;
  bool hasSelection = selectAircraft(result.candidates, config, selected,
                     selectedEmergencyHex, advanceEmergency,
                     emergencyCount, emergencyIndex);
#if FLIGHTWALL_HAS_MATRIX
  const uint32_t selectionRevision = finderRequestRevision.load(std::memory_order_acquire);
  const uint32_t selectionRequestedAt = finderRequestedAt.load(std::memory_order_relaxed);
#endif
  const Aircraft *manual = manualAircraftSelection.resolve(result.candidates, now,
      hasSelection && selected.emergency, aircraftIdentity);
  if (manual) { selected = *manual; hasSelection = true; }
  const bool trackingSelected=flightTracker.fresh(now) && trackedAircraft.available() && !(hasSelection && selected.emergency);
  if(trackingSelected){selected=trackedAircraft[0];TrackingNavigation::reproject(selected,siteLatitude,siteLongitude,viewHeading);hasSelection=true;next.tracked=true;}
  if (hasSelection) {
    if (selected.emergency) {
      if (emergencyCount <= 1 || !emergencySelectionStarted ||
          selectedEmergencyHex != previousEmergencyHex)
        emergencySelectionStarted = now;
    } else {
      emergencySelectionStarted = 0;
    }
    const bool newRouteSession =
        routeObservationRequiresRefresh(selected, millis());
    if (newRouteSession) routeClient.removeCacheEntry(selected.flight);
    const bool retryRoute =
        (currentRoute.status == "unavailable" || currentRoute.status == "rejected") &&
        uint32_t(millis() - lastRouteAttempt) >= 60000U;
    if (manualRouteActive && (selected.flight != routedFlight || newRouteSession)) {
      // Flight selection keeps running during the collection window. Never
      // attach the previous aircraft's route to a newly selected callsign.
      routedFlight = selected.flight;
      currentRoute = {};
      currentRoute.status = "pending";
    }
    if (!manualRouteActive && (selected.flight != routedFlight || retryRoute || newRouteSession ||
        currentRoute.status == "pending" || routeClient.primaryResultReady(selected.flight))) {
      const uint32_t attemptStarted = millis();
      RouteResult pendingRoute;
      if (!selected.flight.startsWith("TEST")) {
        NetworkPhaseScope phase(NetworkPhase::Route);
        const RouteContext routeContext = routeContextForAircraft(selected);
        pendingRoute = routeClient.lookup(selected.flight, routeContext,
                                          result.feedTimestamp);
        if (networkOperationCancelled()) return false;
      }
      // Publish only after reacquiring state and checking the request revision.
      // In particular, do not overwrite a cache/config action made during IO.
      const bool keepRouteWhilePending = pendingRoute.status == "pending" &&
          selected.flight == routedFlight && selected.hex == networkFlight.hex &&
          !newRouteSession && currentRoute.found();
      routedFlight = selected.flight;
      lastRouteAttempt = attemptStarted;
      if (!keepRouteWhilePending) currentRoute = std::move(pendingRoute);
      lastRouteError = routeClient.lastError();
    }

    next.available = true;
#if FLIGHTWALL_HAS_MATRIX
    next.finderSelectionRevision = manual ? selectionRevision : 0;
    next.finderRequestedAt = selectionRequestedAt;
#endif

    next.emergency = selected.emergency;
    next.hasPosition = selected.hasPosition;
    next.onGround = selected.onGround;
    next.hex = selected.hex;
    next.flight = selected.flight.length() ? selected.flight : selected.hex;
    next.squawk = selected.squawk;
    next.emergencyCount = static_cast<uint8_t>(emergencyCount > 255 ? 255 : emergencyCount);
    next.emergencyIndex = selected.emergency
        ? static_cast<uint8_t>(emergencyIndex > 254 ? 255 : emergencyIndex + 1)
        : 0;
    next.specialType = selected.specialTypes.empty()
                           ? "" : selected.specialTypes.front();
    const String code = resolvedAirlineCode(selected.flight, currentRoute.airlineCode);
    const String translatedAirline = airlineDisplayName(code);
    if (!code.isEmpty() && translatedAirline.isEmpty())
      rememberUnknownAirline(code);
    String providedAirline = selected.airline;
    providedAirline.trim();
    String providedAirlineComparison = providedAirline;
    providedAirlineComparison.toUpperCase();
    if (isSecuriteCivileCallsign(selected.flight)) {
      next.airline = translatedAirline;
    } else if (selected.flight.startsWith("BPO")) {
      next.airline = "Bundespolizei";
    } else if (isGermanAirforceCallsign(selected.flight)) {
      next.airline = "German Airforce";
    } else if (selected.flight.startsWith("IAM")) {
      next.airline = "Italian Air Force";
    } else if (isMilitaryCallsign(selected.flight)) {
      next.airline = "Military";
    } else {
      String overrideAirline;
      if (lookupOverrideAirline(code, overrideAirline)) next.airline = overrideAirline;
      else next.airline = providedAirline.length() &&
                             providedAirlineComparison != "UNKNOWN"
                         ? providedAirline
                         : translatedAirline;
    }
    if (next.airline.isEmpty()) next.airline = code;
    if (next.airline.isEmpty() && next.specialType.length())
      next.airline = specialTypeDisplayName(next.specialType);
    next.type = selected.type;
    next.typeDescription = selected.description;
    next.direction = selected.direction;
    next.verticalMotion = verticalMotion(selected);
    next.motion = selected.motion;
    next.origin = currentRoute.origin;
    next.destination = currentRoute.destination;
    next.routeCodes = currentRoute.routeCodes;
    next.routeNames = currentRoute.routeNames;
    next.originName = currentRoute.originName;
    next.destinationName = currentRoute.destinationName;
    next.distanceKm = selected.hasPosition ? selected.distanceKm : NAN;
    next.altitudeFt = selected.hasAltitude ? selected.altitudeFt : NAN;
    next.speedKmh = selected.hasSpeed ? selected.speedKn * 1.852f : NAN;
    next.cpaKm = selected.hasCpa ? selected.cpaKm : NAN;
    next.cpaMinutes = selected.hasCpaMinutes && selected.cpaMinutes >= 0.0f
                          ? selected.cpaMinutes : NAN;
    next.cpaReferenceMs = !isnan(next.cpaMinutes) && next.motion != "departing"
                              ? millis() : 0;
    next.verticalRateFpm = selected.hasVerticalRate
                               ? selected.verticalRateFpm : NAN;
    next.courseDegrees=TrackingNavigation::reportedCourse(selected);
    next.bearing = selected.hasPosition ? selected.bearing : NAN;
    next.relativeBearing = selected.hasPosition
                               ? relativeBearing(selected.bearing, viewHeading)
                               : NAN;
    next.selectionReason = aircraftSelectionReason(
        selected, result.candidates, config, emergencyCount, emergencyIndex);
    if(trackingSelected)next.selectionReason=uiText("Flugverfolgung","Flight tracking");
    if (manual && !trackingSelected) next.selectionReason = uiText("Manuelle Radar-Auswahl", "Manual radar selection");
    if (selected.emergency || !selected.specialTypes.empty())
      markSpecialChronicleDisplayed(selected, next);
    updateDailyJournal(selected, next);
  } else {
    emergencySelectionStarted = 0;
    routedFlight = "";
    currentRoute = {};
  }

  routePrefetchCandidates=static_cast<uint8_t>(result.routeTargets.count);
  if (config.routePrefetch) {
    NetworkPhaseScope phase(NetworkPhase::Route);
    bool worked=routeClient.finishPrefetch(result.feedTimestamp);
    if (networkOperationCancelled()) return false;
    for(size_t i=0;!worked && i<result.routeTargets.count;++i) {
      const auto &target=result.routeTargets.entries[i];
      if (hasSelection && selected.flight==target.callsign) continue;
      Aircraft observed;
      observed.flight=target.callsign;observed.hex=target.hex;
      if (routeObservationRequiresRefresh(observed,millis())) routeClient.removeCacheEntry(observed.flight);
      worked=routeClient.prefetch(target.callsign,routeContextForPrefetch(target),result.feedTimestamp);
      if (networkOperationCancelled()) return false;
    }
    if(worked)++routePrefetchOperations;
  }

  static double trailLatitude = NAN, trailLongitude = NAN;
  static float trailRadius = NAN, trailHeading = NAN;
  static bool trailSport = false, trailAltitude = false, trailHideGround = false;
  static int trailMaxAltitude = 0;
  static uint8_t trailSource = 255;
  if (!radarTrailsEnabled || trailLatitude != siteLatitude ||
      trailLongitude != siteLongitude || trailRadius != displayRadiusKm ||
      trailHeading != viewHeading || trailSport != hideSportAircraft ||
      trailAltitude != altitudeFilterEnabled || trailMaxAltitude != maximumAltitudeFt ||
      trailSource != successfulSource ||
      trailHideGround != radarHideGround.load(std::memory_order_relaxed)) {
    if (radarTrailStorage) radarTrailStorage->tracker.clear();
    trailLatitude = siteLatitude; trailLongitude = siteLongitude;
    trailRadius = displayRadiusKm; trailHeading = viewHeading;
    trailSport = hideSportAircraft; trailAltitude = altitudeFilterEnabled;
    trailMaxAltitude = maximumAltitudeFt; trailSource = successfulSource;
    trailHideGround = radarHideGround.load(std::memory_order_relaxed);
  }
  const uint32_t trailNow = millis();
  if (xSemaphoreTake(flightMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    networkFlight = next;
    networkRadarPointCount = 0;
    const uint64_t selectedIdentity = next.available
        ? aircraftIdentity(selected) : 0;
    // Preserve the selected target and all selection-relevant traffic before
    // filling the remaining fixed capacity with the wider radar surroundings.
    constexpr bool extendedRadarViewport = FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64;
    for (uint8_t pass = 0; pass < (extendedRadarViewport ? 4 : 3); ++pass) {
      for (const Aircraft &candidate : result.candidates) {
        if (!radarGroundVisible(candidate.onGround)) continue;
        if (!candidate.hasPosition ||
            networkRadarPointCount >= RADAR_POINT_LIMIT) continue;
        const bool isSelected = selectedIdentity &&
            aircraftIdentity(candidate) == selectedIdentity;
        const bool special = !candidate.specialTypes.empty();
        const bool selectionRelevant = candidate.emergency ||
            candidate.distanceKm <= displayRadiusKm ||
            (special && candidate.distanceKm <= displayRadiusKm * 2.0F);
        if ((pass == 0 && !isSelected) ||
            (pass == 1 && (isSelected || !selectionRelevant)) ||
            (pass == 2 && (isSelected || selectionRelevant)) ||
            (pass == 3 && isSelected)) continue;
        if (hideSportAircraft && candidate.sportAircraft && !special) continue;
        int16_t radarX = 0;
        int16_t radarY = 0;
        if (!radarPointCoordinates(
                candidate.distanceKm, candidate.bearing, radarX, radarY, MATRIX_WIDTH, extendedRadarViewport))
          continue;
        const bool addedRowsOnly = radarY < 0 || radarY >= 32;
        if (!radarCollectionPass(pass, isSelected, selectionRelevant, addedRowsOnly)) continue;
        RadarPoint &point = networkRadarPoints[networkRadarPointCount++];
        RadarTrailSnapshot *trail = radarTrailStorage
            ? &radarTrailStorage->network[networkRadarPointCount - 1] : nullptr;
        if (trail) {
          trail->trailCount = 0;
#if FLIGHTWALL_HAS_MATRIX
          IdleRadarLabels::copyName(trail->callsign, candidate.flight.c_str());
          if (!trail->callsign[0]) IdleRadarLabels::copyName(trail->callsign, candidate.registration.c_str());
#endif
        }
        if (radarTrailsEnabled && trail &&
            (candidate.hex.length() || candidate.registration.length() || candidate.flight.length())) {
          const float angle = candidate.bearing * PI / 180.0F;
          const auto *track = radarTrailStorage->tracker.update(aircraftIdentity(candidate),
              sinf(angle) * candidate.distanceKm,
              cosf(angle) * candidate.distanceKm, trailNow);
          if (track) {
            for (size_t j = 0; j + 1 < track->count; ++j) {
              const auto &fix = track->fixes[j];
              int16_t x = 0, y = 0;
              if (!radarPointCoordinates(hypotf(fix.east, fix.north),
                      atan2f(fix.east, fix.north) * 180.0F / PI, x, y, MATRIX_WIDTH, extendedRadarViewport) ||
                  (x == radarX && y == radarY)) continue;
              bool duplicate = false;
              for (uint8_t k = 0; k < trail->trailCount; ++k) {
                auto &dot = trail->trail[k];
                if (dot.x == x && dot.y == y) {
                  dot.time = fix.time; duplicate = true; break;
                }
              }
              if (!duplicate) {
                auto &dot = trail->trail[trail->trailCount++];
                dot.x = x; dot.y = y; dot.time = fix.time;
              }
            }
          }
        }
        point.identity = aircraftIdentity(candidate);
        point.distanceKm = candidate.distanceKm;
        point.bearing = candidate.bearing;
        point.flags = isSelected ? RADAR_POINT_SELECTED : 0;
        if (special) point.flags |= RADAR_POINT_SPECIAL;
        if (candidate.emergency) point.flags |= RADAR_POINT_EMERGENCY;
        if (candidate.onGround) point.flags |= RADAR_POINT_GROUND;
        if (candidate.distanceKm > displayRadiusKm)
          point.flags |= RADAR_POINT_OUTSIDE_RADIUS;
      }
    }
    networkLastSuccessfulPoll = millis();
    networkLastError = "";
    xSemaphoreGive(flightMutex);
  }
  publishTrackingView();
  lastAdsbSuccess = millis();
  lastAdsbError = "";
  Serial.printf("ADS-B: %u aircraft, %u candidates, selection %s\r\n",
                static_cast<unsigned>(lastReceivedAircraft),
                static_cast<unsigned>(lastCandidateAircraft),
                next.available ? next.flight.c_str() : "none");
  return true;
}


String checked(bool value) {
  return value ? " checked" : "";
}


String selected(bool value) {
  return value ? " selected" : "";
}


String minutesAsTime(uint16_t minutes) {
  minutes %= 24 * 60;
  char value[6];
  snprintf(value, sizeof(value), "%02u:%02u", minutes / 60, minutes % 60);
  return String(value);
}


bool parseTimeMinutes(const String &value, uint16_t &minutes) {
  if (value.length() != 5 || value[2] != ':' ||
      !isDigit(value[0]) || !isDigit(value[1]) ||
      !isDigit(value[3]) || !isDigit(value[4])) return false;
  const uint8_t hours = value.substring(0, 2).toInt();
  const uint8_t mins = value.substring(3, 5).toInt();
  if (hours > 23 || mins > 59) return false;
  minutes = hours * 60 + mins;
  return true;
}


String htmlEscape(String value) {
  value.replace("&", "&amp;");
  value.replace("\"", "&quot;");
  value.replace("<", "&lt;");
  value.replace(">", "&gt;");
  return value;
}


String journalFlightHtml(const String &flight, const String &hex) {
  String callsign = flight;
  callsign.trim();
  if (callsign.isEmpty()) return htmlEscape(hex);
  String encoded;
  for (const unsigned char *character =
           reinterpret_cast<const unsigned char *>(callsign.c_str());
       *character; ++character) {
    const unsigned char value = *character;
    if ((value >= 'A' && value <= 'Z') ||
        (value >= 'a' && value <= 'z') ||
        (value >= '0' && value <= '9') || value == '-' || value == '_' ||
        value == '.' || value == '~') {
      const char literal[] = {static_cast<char>(value), 0};
      encoded += literal;
    } else {
      const char digits[] = "0123456789ABCDEF";
      const char escaped[] = {'%', digits[value >> 4], digits[value & 15], 0};
      encoded += escaped;
    }
  }
  return String("<a class=\"flightAwareLink\" href=\"https://www.flightaware.com/live/flight/") +
         encoded + "\" target=\"_blank\" rel=\"noopener noreferrer\">" +
         htmlEscape(flight) + "</a>";
}


String pageName(uint8_t page) {
  if (page == 0) return uiText("Flugdaten", "Flight data");
  if (page == 1) return uiText("Airline und Route", "Airline and route");
  if (page == 2) return uiText("CPA und Sondertyp", "CPA and special type");
  if (page == 3) return uiText("Flughafennamen", "Airport names");
  if (page == 4) return uiText("Freitext", "Custom text");
  if (page == 5) return uiText("Kompaktansicht", "Compact view");
  if (page == 6) return uiText("Kompakt + Flughäfen", "Compact + airports");
  return uiText("Radaransicht", "Radar view");
}


String resetReasonText() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return uiText("Einschalten", "Power on");
    case ESP_RST_SW: return uiText("Software-Neustart", "Software restart");
    case ESP_RST_PANIC: return uiText("Absturz/Panic", "Crash/panic");
    case ESP_RST_INT_WDT: return "Interrupt-Watchdog";
    case ESP_RST_TASK_WDT: return "Task-Watchdog";
    case ESP_RST_WDT: return "Watchdog";
    case ESP_RST_BROWNOUT: return uiText("Unterspannung", "Brownout");
    case ESP_RST_EXT: return uiText("Externer Reset", "External reset");
    case ESP_RST_DEEPSLEEP: return "Deep-Sleep";
    default: return String(uiText("Unbekannt", "Unknown")) + " (" +
                    String(static_cast<int>(esp_reset_reason())) + ")";
  }
}


String uptimeText() {
  uint32_t seconds = millis() / 1000;
  const uint32_t days = seconds / 86400;
  seconds %= 86400;
  const uint8_t hours = seconds / 3600;
  seconds %= 3600;
  const uint8_t minutes = seconds / 60;
  return String(days) + "d " + String(hours) + "h " + String(minutes) + "m";
}


float chipTemperatureC() {
  return temperatureRead();
}


String jsonEscape(String value) {
  value.replace("\\", "\\\\");
  value.replace("\"", "\\\"");
  value.replace("\r", " ");
  value.replace("\n", " ");
  return value;
}


String jsonNumberOrNull(float value, uint8_t decimals=1);
void appendFlightTrackingJson(PsramBuffer &json) {
 const uint32_t now=millis();const bool fresh=flightTracker.fresh(now);
 json+="{\"active\":";json+=flightTracker.active(now)?"true":"false";
 json+=",\"callsign\":\"";json+=jsonEscape(flightTracker.callsign());
 json+="\",\"hex\":\"";json+=jsonEscape(flightTracker.hex());
 json+="\",\"state\":\"";json+=flightTracker.state(now);
 json+="\",\"fresh\":";json+=fresh?"true":"false";
 json+=",\"age_seconds\":";json+=flightTracker.seen()?String(flightTracker.age(now)/1000):String("null");
 json+=",\"remaining_seconds\":";json+=String((flightTracker.remainingMs(now)+999)/1000);
 json+=",\"phase\":\"";json+=fresh?FlightTracking::code(flightTracker.phase(now)):"unknown";
 json+="\",\"phase_text\":\"";json+=jsonEscape(fresh?FlightTracking::text(flightTracker.phase(now),uiEnglish):uiText("Keine aktuelle Flugphase","No current flight phase"));
 json+="\",\"geographic_text\":\"";json+=jsonEscape(fresh?trackingPlace.name:"");
 json+="\",\"geographic_code\":\"";json+=jsonEscape(fresh?trackingPlace.code:"");
 json+="\",\"geographic_approximate\":true,\"near_airport\":\"";json+=jsonEscape(fresh?trackingAirport:"");
 json+="\",\"source\":\"";json+=jsonEscape(trackingSource);
 json+="\",\"error\":\"";json+=jsonEscape(trackingError);
 json+="\",\"http_status\":";json+=String(trackingHttp);
 const auto nav=fresh?currentTrackingNavigation():TrackingNavigation::Values{};
 json+=",\"distance_km\":";json+=jsonNumberOrNull(nav.distanceKm);
 json+=",\"bearing_degrees\":";json+=jsonNumberOrNull(nav.bearing);
 json+=",\"bearing_compass\":\"";json+=TrackingNavigation::compass(nav.bearing,uiEnglish);json+="\"";
 json+=",\"relative_bearing\":";json+=jsonNumberOrNull(nav.relative);
 json+=",\"look_direction\":\"";json+=TrackingNavigation::relativeText(nav.relative,uiEnglish);json+="\"";
 json+=",\"course_degrees\":";json+=jsonNumberOrNull(nav.course);
 json+=",\"course_compass\":\"";json+=TrackingNavigation::compass(nav.course,uiEnglish);json+="\"";
 const auto destination=currentTrackingDestination();
 json+=",\"destination\":\"";json+=jsonEscape(destination.code);json+="\"";
 json+=",\"destination_name\":\"";json+=jsonEscape(destination.name);json+="\"";
 json+=",\"samples\":";json+=String(flightTracker.samples());
 json+=",\"psram_bytes\":";json+=String(trackedAircraft.allocatedBytes());json+="}";
}

void sendPsramResponse(const char *type, const PsramBuffer &body,
                       size_t offset=0, size_t count=SIZE_MAX, int statusCode=200) {
  if (body.failed() || offset > body.length()) {
    webServer.send(503, "text/plain; charset=utf-8", "Insufficient PSRAM for response");
    return;
  }
  const size_t available=body.length()-offset;
  if (count > available) count=available;
  webServer.setContentLength(count);
  webServer.send(statusCode,type,"");
  if (count) webServer.sendContent(body.c_str()+offset,count);
}


PsramBuffer escapedProfileAttribute(const PsramBuffer &input) {
  PsramBuffer escaped;
  for (size_t i = 0; i < input.length(); ++i) {
    switch (input.c_str()[i]) {
      case '&': escaped += "&amp;"; break;
      case '<': escaped += "&lt;"; break;
      case '>': escaped += "&gt;"; break;
      case '"': escaped += "&quot;"; break;
      default: escaped += input.c_str()[i]; break;
    }
  }
  return escaped;
}

void fillSitePageValues(PsramBuffer &page, const char *site, const char *callsign,
                        const char *profiles = nullptr, const char *airports = nullptr) {
  if (page.failed()) return;
  struct Field { const char *token; const char *value; };
  const Field fields[] = {{"%FW_SITE_NAME%", site}, {"%FW_ROUTE_TEST_CALLSIGN%", callsign},
      {"%FW_SITE_PROFILES%", profiles}, {"%FW_SITE_AIRPORTS%", airports}};
  PsramBuffer output;
  size_t capacity = page.length();
  for (const auto &field : fields) if (field.value) capacity += strlen(field.value);
  output.reserve(capacity);
  for (size_t i = 0; i < page.length();) {
    bool replaced = false;
    if (page.c_str()[i] == '%') for (const auto &field : fields) {
      const size_t size = strlen(field.token);
      if (field.value && i + size <= page.length() && !memcmp(page.c_str() + i, field.token, size)) {
        output += field.value; i += size; replaced = true; break;
      }
    }
    if (!replaced) output += page.c_str()[i++];
  }
  page = std::move(output);
}

bool applyActiveSiteProfile(JsonObjectConst profile, bool forceReset = false) {
  if (profile.isNull()) return false;
  const double lat = profile["latitude"], lon = profile["longitude"];
  const double height = profile["elevation_m"], heading = profile["view_heading"];
  const bool changed = forceReset || siteLatitude != lat || siteLongitude != lon ||
      observerElevationM != static_cast<float>(height) || viewHeading != static_cast<float>(heading);
  if (siteLatitude != lat || siteLongitude != lon ||
      observerElevationM != static_cast<float>(height))
    weatherTrendEpoch.fetch_add(1, std::memory_order_relaxed);
  siteName = profile["name"].as<const char*>(); siteLatitude = lat; siteLongitude = lon;
  observerElevationM = height; viewHeading = heading;
  if (changed) {
    manualAircraftSelection.clear();
    if (radarTrailStorage) radarTrailStorage->tracker.clear();
    if (xSemaphoreTake(flightMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      networkFlight = {}; networkRadarPointCount = 0; networkLastSuccessfulPoll = 0;
      xSemaphoreGive(flightMutex);
    }
    routedFlight = ""; currentRoute = {};
    pollRequested = true;
  }
  return changed;
}

bool siteProfilesError(int status = 400) {
  webServer.send(status, "text/plain; charset=utf-8", uiText(
      "Ungültige Standortprofile oder Standortdaten (maximal 16 Profile).",
      "Invalid site profiles or site data (maximum 16 profiles)."));
  return false;
}

bool prepareSiteProfilesSubmission(SiteProfiles &staged) {
  if (webServer.hasArg("siteProfiles")) {
    const String json = webServer.arg("siteProfiles");
    if (!staged.decode(json.c_str(), json.length())) return false;
  } else if (!staged.copyFrom(siteProfiles())) return false;
  // Visible fields remain authoritative for the active profile, including old
  // clients and forms submitted without the profile editor's JavaScript.
  const JsonObjectConst base = staged.selected();
  const String baseName = base["name"].as<const char*>();
  const double lat = base["latitude"], lon = base["longitude"];
  const double height = base["elevation_m"], heading = base["view_heading"];
  auto number = [&](const char *field, double fallback) {
    if (!webServer.hasArg(field)) return fallback;
    const String text = webServer.arg(field); char *end = nullptr;
    const double result = strtod(text.c_str(), &end);
    return end != text.c_str() && !*end ? result : NAN;
  };
  return staged.updateActive(webServer.hasArg("siteName") ? webServer.arg("siteName") : baseName,
      number("siteLat", lat), number("siteLon", lon),
      number("observerElevation", height), number("viewHeading", heading));
}

bool prepareSiteProfilesRestore(JsonObjectConst settings, SiteProfiles &staged) {
  if (!settings["site_profiles"].isUnbound() || !settings["active_site_profile"].isUnbound())
    return staged.assign(settings["site_profiles"], settings["active_site_profile"]);
  // Legacy backups replace the active location, without discarding other profiles.
  for (const char *key : {"site_latitude", "site_longitude", "observer_elevation_m", "view_heading"})
    if (!settings[key].isUnbound() && !settings[key].is<double>()) return false;
  if (!staged.copyFrom(siteProfiles())) return false;
  return staged.updateActive(settings["site_name"].isUnbound() ? siteName : String(settings["site_name"].as<const char*>()),
      settings["site_latitude"].isUnbound() ? siteLatitude : settings["site_latitude"].as<double>(),
      settings["site_longitude"].isUnbound() ? siteLongitude : settings["site_longitude"].as<double>(),
      settings["observer_elevation_m"].isUnbound() ? observerElevationM : settings["observer_elevation_m"].as<double>(),
      settings["view_heading"].isUnbound() ? viewHeading : settings["view_heading"].as<double>());
}

void handleSiteAirports() {
  const String lat = webServer.arg("lat"), lon = webServer.arg("lon");
  char *end = nullptr; const double latitude = strtod(lat.c_str(), &end);
  if (end == lat.c_str() || *end || !isfinite(latitude) || fabs(latitude) > 90) { siteProfilesError(); return; }
  const double longitude = strtod(lon.c_str(), &end);
  if (end == lon.c_str() || *end || !isfinite(longitude) || fabs(longitude) > 180) { siteProfilesError(); return; }
  webServer.sendHeader("Cache-Control", "no-store");
  const PsramBuffer json = nearbyAirportTemplates(latitude, longitude);
  sendPsramResponse("application/json; charset=utf-8", json);
}


PsramBuffer settingsProfilesJson() {
  JsonDocument d(&temporaryJsonAllocator());
  d["profiles"] = settingsProfiles().profiles();
  SettingsProfiles::fieldNames(d["fields"].to<JsonArray>());
  d["storage_error"] = settingsProfilesStorageError;
  SettingsProfileNvs::appendSnapshot(d["nvs_diagnostic"]["current"].to<JsonObject>(), SettingsProfileNvs::snapshot());
  SettingsProfileStorage::appendDiagnostic(d["storage_diagnostic"].to<JsonObject>());
  PsramBuffer out;
  if(d.overflowed()) out.reserve(PsramBuffer::maximumSize+1);
  else serializeJson(d,out);
  return out;
}

void handleSettingsProfiles(bool write) {
  if(otaPassword.length()>=8 && !webServer.authenticate("admin",otaPassword.c_str())) {
    webServer.requestAuthentication(); return;
  }
  webServer.sendHeader("Cache-Control","no-store");
  if(!write) { sendPsramResponse("application/json; charset=utf-8",settingsProfilesJson()); return; }
  if(webServer.header("X-FlightWall-Profiles")!="1") {webServer.send(400,"text/plain","Missing profile request header");return;}
  const String body=webServer.arg("plain");
  if(body.length()>SettingsProfiles::MaxBytes){webServer.send(413,"text/plain","Profile request too large");return;}
  JsonDocument request(&temporaryJsonAllocator());
  if(deserializeJson(request,body.c_str(),body.length())||request.overflowed()||!request["action"].is<const char*>()||!request["index"].is<int>()) {
    webServer.send(400,"text/plain","Invalid profile request");return;
  }
  SettingsProfiles staged;
  if(!staged.assign(settingsProfiles().profiles()) || !staged.change(request["action"].as<const char*>(),request["index"].as<int>(),request["name"]|"",request["values"])) {
    webServer.send(400,"text/plain; charset=utf-8",uiText("Ungültiges Profil: eindeutiger Name, passende Werte und höchstens acht Profile erforderlich.","Invalid profile: unique name, compatible values and at most eight profiles required."));return;
  }
  const PsramBuffer bytes=staged.encodeStorage();
  if(bytes.failed()){webServer.send(503,"text/plain","Profile memory unavailable");return;}
  settingsWritePreparing=true;
  if(xSemaphoreTake(preferencesMutex,pdMS_TO_TICKS(1000))!=pdTRUE){settingsWritePreparing=false;webServer.send(503,"text/plain","Preferences busy");return;}
  settingsWritePreparing=false;settingsWriteInProgress=true;
  const bool saved=SettingsProfileStorage::save(staged);
  xSemaphoreGive(preferencesMutex);settingsWriteInProgress=false;
  if(!saved){
    char error[600];
    SettingsProfileStorage::failureText(uiEnglish,error,sizeof(error));
    webServer.send(503,"text/plain; charset=utf-8",error);return;
  }
  settingsProfiles().swap(staged);settingsProfilesStorageError=false;
  sendPsramResponse("application/json; charset=utf-8",settingsProfilesJson());
}

PsramBuffer configurationJson() {
  JsonDocument document(&temporaryJsonAllocator());
  document["format"] = "flightwall-config-v1";
  document["firmware"] = APP_VERSION;
  document["device_variant"] = DEVICE_VARIANT;
  document["settings_profiles"] = settingsProfiles().profiles();
  JsonObject settings = document["settings"].to<JsonObject>();
  settings["wifi_ssid"] = wifiSsid;
  settings["wifi_password"] = wifiPassword;
  settings["ota_password"] = otaPassword;
  settings["ui_english"] = uiEnglish;
  settings["status_led"] = statusLedBrightnessMode;
  settings["display_enabled"] = displayEnabled;
  settings["environment_idle"] = environmentIdleDisplayEnabled;
  settings["wind_warning_enabled"] = windWarningEnabled.load(std::memory_order_relaxed);
  settings["wind_warning_threshold_kph"] = windWarningThreshold.load(std::memory_order_relaxed);
  settings["mqtt_enabled"] = mqttWeatherEnabled;
  settings["mqtt_host"] = mqttHost;
  settings["mqtt_port"] = mqttPort;
  settings["mqtt_user"] = mqttUser;
  settings["mqtt_password"] = mqttPassword;
  settings["wind_direction_topic"] = windDirectionTopic;
  settings["wind_speed_topic"] = windSpeedTopic;
  settings["wind_gust_topic"] = windGustTopic;
  settings["rain_topic"] = rainTopic;
  settings["mqtt_temperature_topic"] = mqttTemperatureTopic;
  settings["mqtt_humidity_topic"] = mqttHumidityTopic;
  settings["mqtt_pressure_topic"] = mqttPressureTopic;
  settings["mqtt_dew_point_topic"] = mqttDewPointTopic;
  settings["mqtt_weather_elevation_m"] = mqttWeatherElevationM;
  settings["quiet_hours"] = quietHoursEnabled;
  settings["quiet_start"] = quietHoursStartMinutes;
  settings["quiet_end"] = quietHoursEndMinutes;
  settings["automatic_brightness"] = automaticBrightnessEnabled;
  settings["manual_brightness"] = manualBrightnessIndex;
  settings["low_lux"] = lowLuxThreshold;
  settings["high_lux"] = highLuxThreshold;
  settings["display_radius_km"] = displayRadiusKm;
  settings["observer_elevation_m"] = observerElevationM;
  settings["far_elevation_deg"] = farDirectionElevationDeg;
  settings["adsb_url_1"] = adsbUrl1;
  settings["adsb_url_2"] = adsbUrl2;
  settings["preferred_adsb_source"] = activeAdsbSource;
  settings["automatic_adsb_failover"] = automaticAdsbFailover;
  settings["route_url"] = routeUrl;
  settings["site_profiles"] = siteProfiles().profiles();
  settings["active_site_profile"] = siteProfiles().active();
  settings["site_name"] = siteName;
  settings["site_latitude"] = siteLatitude;
  settings["site_longitude"] = siteLongitude;
  settings["view_heading"] = viewHeading;
  settings["radar_trails_enabled"] = radarTrailsEnabled;
  settings["radar_hide_ground"] = radarHideGround.load(std::memory_order_relaxed);
  settings["radar_sweep_interval_seconds"] = radarSweepIntervalSeconds;
  settings["radar_sweep_duration_ms"] = radarSweepDurationMs.load(std::memory_order_relaxed);
  settings["radar_sweep_style"] = RadarSweep::styleName(radarSweepLine.load(std::memory_order_relaxed));
  settings["routes_enabled"] = routesEnabled;
  settings["adsbdb_fallback"] = adsbDbFallbackEnabled;
  settings["hide_sport_aircraft"] = hideSportAircraft;
  settings["altitude_filter"] = altitudeFilterEnabled;
  settings["maximum_altitude_ft"] = maximumAltitudeFt;
#if FLIGHTWALL_HAS_MATRIX
  settings["aircraft_finder_enabled"] = aircraftFinderEnabled.load(std::memory_order_relaxed);
  settings["quiet_matrix_mode"] = quietMatrixDim.load(std::memory_order_relaxed) ? "dim" : "off";
  settings["radar_show_radius"] = radarShowRadius.load(std::memory_order_relaxed);
  settings["matrix_rain_enabled"] = matrixRainEnabled.load(std::memory_order_relaxed);
  settings["christmas_idle_enabled"] = christmasIdleEnabled.load(std::memory_order_relaxed);
  settings["christmas_pterosaur_enabled"] = christmasPterosaurEnabled.load(std::memory_order_relaxed);
  const uint32_t board = airportBoardSetting.load(std::memory_order_relaxed);
  settings["airport_board_enabled"] = (board & AirportBoard::Enabled) != 0;
  settings["airport_board_code"] = airportBoardCode(board);
  settings["christmas_unicorn_enabled"] = christmasUnicornEnabled.load(std::memory_order_relaxed);
  settings["matrix_page_profile"] = matrixSimplePages.load(std::memory_order_relaxed) ? "simple" : "classic";
  settings["boot_show_ip"] = bootShowIp.load(std::memory_order_relaxed);
  settings["matrix_rotation_180"] = matrixRotation180.load(std::memory_order_relaxed);
  settings["matrix_orientation"] = AutoMatrixOrientation::name(matrixOrientationMode.load(std::memory_order_relaxed));
  settings["matrix_auto_invert"] = matrixAutoInvert.load(std::memory_order_relaxed);
  settings["brightness_buttons_enabled"] = brightnessButtonsEnabled.load(std::memory_order_relaxed);
  settings["matrix_reduced_width"] = matrixReducedWidth.load(std::memory_order_relaxed);
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32
  settings["radar_idle_enabled"] = radarIdleEnabled.load(std::memory_order_relaxed);
#endif
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  settings["matrix_idle_radar"] = RadarIdle::name(matrixIdleRadar.load(std::memory_order_relaxed));
  settings["matrix_radar_labels"] = IdleRadarLabels::layoutName(matrixRadarLabels.load(std::memory_order_relaxed));
  settings["matrix_layout"] = LargeMatrixLayout::name(matrixLargeLayout.load(std::memory_order_relaxed));
#endif
  settings["custom_text"] = customPageText;
  settings["custom_scroll_speed"] = customScrollSpeed;
  settings["smooth_transitions"] = smoothTransitions;
  JsonArray pages = settings["pages"].to<JsonArray>();
  for (uint8_t page = 0; page < PAGE_COUNT; ++page) {
    JsonObject item = pages.add<JsonObject>();
    item["enabled"] = pageEnabled[page];
    item["duration_ms"] = pageDurationMs[page];
    item["order"] = pageOrder[page];
  }
#endif
  PsramBuffer json;
  if (document.overflowed()) json.reserve(PsramBuffer::maximumSize+1);
  else serializeJsonPretty(document, json);
  return json;
}


void handleConfigurationDownload() {
  if (otaPassword.length() >= 8 &&
      !webServer.authenticate("admin", otaPassword.c_str())) {
    webServer.requestAuthentication();
    return;
  }
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader(
      "Content-Disposition",
      String("attachment; filename=\"flightwall-config-") +
          DEVICE_VARIANT + ".json\"");
  sendPsramResponse("application/json; charset=utf-8", configurationJson());
}


bool validSiteNameSetting(JsonVariantConst value) {
  if (value.isUnbound()) return true; // Older backups do not contain this field.
  if (!value.is<const char*>()) return false;
  const JsonString text = value.as<JsonString>();
  return validSiteName(text.c_str(), text.size());
}


bool validMqttClimateTopic(const String &topic) {
  if(topic.length()>128)return false;
  for(size_t i=0;i<topic.length();++i)if(static_cast<uint8_t>(topic[i])<32 || topic[i]=='#' || topic[i]=='+')return false;
  return true;
}

void handleConfigurationRestore() {
  JsonDocument document(&temporaryJsonAllocator());
  const DeserializationError error =
      deserializeJson(document, webServer.arg("plain"));
  if (error || String(document["format"] | "") != "flightwall-config-v1" ||
      !document["settings"].is<JsonObjectConst>()) {
    webServer.send(400, "text/plain; charset=utf-8",
                   uiText("Ungültige FlightWall-Sicherungsdatei.",
                          "Invalid FlightWall backup file."));
    return;
  }
  JsonObjectConst s = document["settings"].as<JsonObjectConst>();
  SettingsProfiles restoredSettings;
  const bool hasSettingsProfiles=!document["settings_profiles"].isUnbound();
  if(hasSettingsProfiles&&!restoredSettings.assign(document["settings_profiles"])){
    webServer.send(400,"text/plain","Invalid or incompatible settings profiles");return;
  }
  const PsramBuffer restoredSettingsBytes=restoredSettings.encodeStorage();
  if(hasSettingsProfiles&&restoredSettingsBytes.failed()){webServer.send(503,"text/plain","Profile memory unavailable");return;}

#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32
  if (!s["radar_idle_enabled"].isUnbound() && !s["radar_idle_enabled"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid idle radar setting"); return;
  }
#endif
  if (!s["radar_hide_ground"].isUnbound() && !s["radar_hide_ground"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid radar ground filter setting"); return;
  }
#if FLIGHTWALL_HAS_MATRIX
  if (!s["radar_show_radius"].isUnbound() && !s["radar_show_radius"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid radar radius label setting"); return;
  }
  if (!s["aircraft_finder_enabled"].isUnbound() && !s["aircraft_finder_enabled"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid aircraft finder setting"); return;
  }
  const bool hasQuietMatrixMode = !s["quiet_matrix_mode"].isUnbound();
  const JsonString quietMode = s["quiet_matrix_mode"].as<JsonString>();
  const bool restoredQuietDim = quietMode.size() == 3 && !memcmp(quietMode.c_str(), "dim", 3);
  if (hasQuietMatrixMode && !restoredQuietDim &&
      !(quietMode.size() == 3 && !memcmp(quietMode.c_str(), "off", 3))) {
    webServer.send(400, "text/plain", "Invalid quiet hours display mode"); return;
  }
  const bool hasBoardCode = !s["airport_board_code"].isUnbound();
  const bool hasBoardMode = !s["airport_board_enabled"].isUnbound();
  const uint32_t restoredBoardCode = hasBoardCode
      ? AirportBoard::packCode(s["airport_board_code"].as<const char*>()) : 0;
  if ((hasBoardMode && !s["airport_board_enabled"].is<bool>()) ||
      (hasBoardCode && !restoredBoardCode)) {
    webServer.send(400, "text/plain", "Invalid airport board setting"); return;
  }
  if (!s["christmas_unicorn_enabled"].isUnbound() && !s["christmas_unicorn_enabled"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid Christmas unicorn setting"); return;
  }
  if (!s["christmas_pterosaur_enabled"].isUnbound() && !s["christmas_pterosaur_enabled"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid Christmas pterosaur setting"); return;
  }
  if (!s["christmas_idle_enabled"].isUnbound() && !s["christmas_idle_enabled"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid Christmas idle setting"); return;
  }
  if (!s["matrix_rain_enabled"].isUnbound() && !s["matrix_rain_enabled"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid Matrix rain setting"); return;
  }
  if (!s["brightness_buttons_enabled"].isUnbound() && !s["brightness_buttons_enabled"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid brightness buttons setting"); return;
  }
  uint8_t restoredOrientation = AutoMatrixOrientation::Normal;
  const bool hasOrientation = !s["matrix_orientation"].isUnbound();
  if (hasOrientation && (!s["matrix_orientation"].is<const char*>() ||
      !AutoMatrixOrientation::parse(s["matrix_orientation"].as<const char*>(), restoredOrientation))) {
    webServer.send(400, "text/plain", "Invalid Matrix orientation mode"); return;
  }
  if (!s["matrix_auto_invert"].isUnbound() && !s["matrix_auto_invert"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid Matrix auto inversion"); return;
  }
  if (!s["matrix_rotation_180"].isUnbound() && !s["matrix_rotation_180"].is<bool>()) {
    webServer.send(400, "text/plain", "Invalid Matrix rotation setting"); return;
  }
#endif
  if(!s["wind_warning_enabled"].isUnbound() && !s["wind_warning_enabled"].is<bool>()){
    webServer.send(400,"text/plain","Invalid wind warning setting");return;
  }
  if(!s["wind_warning_threshold_kph"].isUnbound() &&
      (!s["wind_warning_threshold_kph"].is<unsigned>() || !WindWarning::validThreshold(s["wind_warning_threshold_kph"].as<unsigned>()))){
    webServer.send(400,"text/plain","Invalid wind warning threshold (1-300 km/h)");return;
  }
  for(const char*field:{"mqtt_temperature_topic","mqtt_humidity_topic","mqtt_pressure_topic","mqtt_dew_point_topic"})if(!s[field].isNull() &&
      (!s[field].is<const char*>() || !validMqttClimateTopic(s[field].as<String>()))){
    webServer.send(400,"text/plain","Invalid MQTT climate topic");return;
  }
  if(!s["mqtt_weather_elevation_m"].isNull() && (!s["mqtt_weather_elevation_m"].is<float>() ||
      !isfinite(s["mqtt_weather_elevation_m"].as<float>()) || s["mqtt_weather_elevation_m"].as<float>()< -500 || s["mqtt_weather_elevation_m"].as<float>()>9000)){
    webServer.send(400,"text/plain","Invalid MQTT station elevation");return;
  }

  const bool restoredWindOn=s["wind_warning_enabled"].isUnbound()?windWarningEnabled.load(std::memory_order_relaxed):s["wind_warning_enabled"].as<bool>();
  const String restoredGustTopic=s["wind_gust_topic"].isUnbound()?windGustTopic:s["wind_gust_topic"].as<String>();
  if(restoredWindOn && (!restoredGustTopic.length()||!validMqttClimateTopic(restoredGustTopic))){
    webServer.send(400,"text/plain","Wind gust topic is required and must be valid");return;
  }
  if (!validSiteNameSetting(s["site_name"])) {
    webServer.send(400, "text/plain; charset=utf-8",
                   uiText("Standortbezeichnung ungültig (maximal 48 Zeichen).",
                          "Invalid site description (maximum 48 characters)."));
    return;
  }
#if FLIGHTWALL_HAS_MATRIX
  bool restoredSimplePages = false;
  const bool hasPageProfile = !s["matrix_page_profile"].isNull();
  if (hasPageProfile && (!s["matrix_page_profile"].is<const char*>() ||
      !SimpleMatrixPages::parse(s["matrix_page_profile"].as<const char*>(), restoredSimplePages))) {
    webServer.send(400, "text/plain", "Invalid matrix page profile"); return;
  }
#endif
  SiteProfiles restoredProfiles;
  if (!prepareSiteProfilesRestore(s, restoredProfiles)) { siteProfilesError(); return; }
  const PsramBuffer restoredProfileBytes = restoredProfiles.encode();
  if (restoredProfileBytes.failed()) { siteProfilesError(503); return; }
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  uint8_t restoredLayout = LargeMatrixLayout::Full;
  const bool hasLayout = !s["matrix_layout"].isNull();
  if (hasLayout && (!s["matrix_layout"].is<const char*>() ||
      !LargeMatrixLayout::parse(s["matrix_layout"].as<const char*>(), restoredLayout))) {
    webServer.send(400, "text/plain; charset=utf-8", uiText("Ungültiges Matrixlayout.", "Invalid matrix layout."));
    return;
  }
  uint8_t restoredRadarLabels = IdleRadarLabels::Footer;
  const bool hasRadarLabels = !s["matrix_radar_labels"].isNull();
  if (hasRadarLabels && (!s["matrix_radar_labels"].is<const char*>() ||
      !IdleRadarLabels::parseLayout(s["matrix_radar_labels"].as<const char*>(), restoredRadarLabels))) {
    webServer.send(400, "text/plain; charset=utf-8", "Invalid radar label layout"); return;
  }
  uint8_t restoredIdleRadar = RadarIdle::Lower;
  const bool hasIdleRadar = !s["matrix_idle_radar"].isNull();
  if (hasIdleRadar && (!s["matrix_idle_radar"].is<const char*>() ||
      !RadarIdle::parse(s["matrix_idle_radar"].as<const char*>(), restoredIdleRadar))) {
    webServer.send(400, "text/plain; charset=utf-8", uiText("Ungültiger Leerlauf-Radarmodus.", "Invalid idle radar mode."));
    return;
  }
#endif
  bool restoredSweepLine = false;
  const bool hasSweepStyle = !s["radar_sweep_style"].isNull();
  if (hasSweepStyle && (!s["radar_sweep_style"].is<const char*>() ||
      !RadarSweep::parseStyle(s["radar_sweep_style"].as<const char*>(), restoredSweepLine))) {
    webServer.send(400, "text/plain; charset=utf-8",
                   uiText("Ungültige Radar-Umlaufdarstellung.", "Invalid radar sweep style."));
    return;
  }
  settingsWritePreparing = true;
  if (xSemaphoreTake(preferencesMutex, pdMS_TO_TICKS(1000)) != pdTRUE) {
    settingsWritePreparing = false;
    webServer.send(503, "text/plain; charset=utf-8", "Preferences busy");
    return;
  }
  settingsWritePreparing = false;
  settingsWriteInProgress = true;
  // Persist verified file profiles first: retiring the legacy blob frees the
  // NVS entries needed by the remaining configuration restore.
  if(hasSettingsProfiles&&!SettingsProfileStorage::save(restoredSettings,true)){
    xSemaphoreGive(preferencesMutex);settingsWriteInProgress=false;
    webServer.send(503,"text/plain","Cannot save settings profiles");return;
  }
  if (preferences.putBytes("siteProfiles", restoredProfileBytes.c_str(), restoredProfileBytes.length()) != restoredProfileBytes.length()) {
    xSemaphoreGive(preferencesMutex); settingsWriteInProgress = false;
    siteProfilesError(503); return;
  }
  auto putString = [&](const char* key, const char* field) {
    if (!s[field].isNull()) preferences.putString(key, s[field].as<String>());
  };
  auto putBool = [&](const char* key, const char* field) {
    if (!s[field].isNull()) preferences.putBool(key, s[field].as<bool>());
  };
  putString("wifiSsid", "wifi_ssid"); putString("wifiPass", "wifi_password");
  putString("otaPass", "ota_password"); putBool("uiEnglish", "ui_english");
  if (!s["status_led"].isNull()) preferences.putUChar("statusLed", constrain(s["status_led"].as<int>(), 0, 2));
#if FLIGHTWALL_HAS_MATRIX
  putBool("matrixRain", "matrix_rain_enabled");
  putBool("xmasIdle", "christmas_idle_enabled");
  putBool("xmasPtero", "christmas_pterosaur_enabled");
  if (hasBoardCode || hasBoardMode) {
    const uint32_t oldBoard = airportBoardSetting.load(std::memory_order_relaxed);
    const uint32_t code = hasBoardCode ? restoredBoardCode : oldBoard & ~AirportBoard::Enabled;
    const bool enabled = hasBoardMode ? s["airport_board_enabled"].as<bool>()
                                    : (oldBoard & AirportBoard::Enabled) != 0;
    preferences.putUInt("airportBoard", code | (enabled ? AirportBoard::Enabled : 0));
  }
  putBool("aircraftFinder", "aircraft_finder_enabled");
  if (hasQuietMatrixMode &&
      restoredQuietDim != quietMatrixDim.load(std::memory_order_relaxed))
    preferences.putBool("quietDim", restoredQuietDim);
  putBool("xmasUnicorn", "christmas_unicorn_enabled");
#endif
  putBool("displayOn", "display_enabled"); putBool("envIdle", "environment_idle");
  putBool("mqttOn", "mqtt_enabled"); putString("mqttHost", "mqtt_host");
  if (!s["mqtt_port"].isNull()) preferences.putUShort("mqttPort", constrain(s["mqtt_port"].as<int>(), 1, 65535));
  putString("mqttUser", "mqtt_user"); putString("mqttPass", "mqtt_password");
  putString("windDirTop", "wind_direction_topic"); putString("windSpdTop", "wind_speed_topic");
  if(!s["wind_warning_enabled"].isUnbound() || !s["wind_warning_threshold_kph"].isUnbound()){
    const uint16_t old=preferences.getUShort("windWarnCfg",WindWarning::DefaultThreshold);
    preferences.putUShort("windWarnCfg",WindWarning::pack(s["wind_warning_enabled"].isUnbound()?bool(old&0x8000):s["wind_warning_enabled"].as<bool>(),
        s["wind_warning_threshold_kph"].isUnbound()?(old&0x7fff):s["wind_warning_threshold_kph"].as<unsigned>()));
  }
  putString("windGstTop", "wind_gust_topic"); putString("rainTop", "rain_topic");
  putString("mqttTempTop", "mqtt_temperature_topic");
  putString("mqttHumTop", "mqtt_humidity_topic");
  putString("mqttPresTop", "mqtt_pressure_topic");
  putString("mqttDewTop", "mqtt_dew_point_topic");
  if(!s["mqtt_weather_elevation_m"].isNull())preferences.putFloat("mqttElevM",s["mqtt_weather_elevation_m"].as<float>());
  putBool("quietOn", "quiet_hours");
  if (!s["quiet_start"].isNull()) preferences.putUShort("quietStart", constrain(s["quiet_start"].as<int>(), 0, 1439));
  if (!s["quiet_end"].isNull()) preferences.putUShort("quietEnd", constrain(s["quiet_end"].as<int>(), 0, 1439));
  putBool("autoLight", "automatic_brightness");
  if (!s["manual_brightness"].isNull()) preferences.putUChar("brightness", constrain(s["manual_brightness"].as<int>(), 0, BRIGHTNESS_LEVEL_COUNT - 1));
  if (!s["low_lux"].isNull()) preferences.putFloat("lowLux", constrain(s["low_lux"].as<float>(), 1.0f, 500.0f));
  if (!s["high_lux"].isNull()) preferences.putFloat("highLux", constrain(s["high_lux"].as<float>(), 50.0f, 50000.0f));
  if (!s["display_radius_km"].isNull()) preferences.putFloat("radiusKm", constrain(s["display_radius_km"].as<float>(), 1.0f, 100.0f));
  if (!s["observer_elevation_m"].isNull()) preferences.putFloat("observerElevM", constrain(s["observer_elevation_m"].as<float>(), -500.0f, 9000.0f));
  if (!s["far_elevation_deg"].isNull()) preferences.putFloat("farAngle", constrain(s["far_elevation_deg"].as<float>(), 10.0f, 45.0f));
  putString("adsbUrl", "adsb_url_1"); putString("adsbUrl2", "adsb_url_2");
  if (!s["preferred_adsb_source"].isNull()) preferences.putUChar("adsbActive", constrain(s["preferred_adsb_source"].as<int>(), 0, 2));
  putBool("adsbFailover", "automatic_adsb_failover"); putString("routeUrl", "route_url");
  const JsonObjectConst restoredSite = restoredProfiles.selected();
  preferences.putString("siteName", restoredSite["name"].as<const char*>());
  preferences.putDouble("siteLat", restoredSite["latitude"].as<double>());
  preferences.putDouble("siteLon", restoredSite["longitude"].as<double>());
  preferences.putFloat("observerElevM", restoredSite["elevation_m"].as<float>());
  preferences.putFloat("heading", restoredSite["view_heading"].as<float>());
  putBool("radarTrails", "radar_trails_enabled");
  putBool("radarHideGnd", "radar_hide_ground");
#if FLIGHTWALL_HAS_MATRIX
  putBool("radarRadius", "radar_show_radius");
#endif
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32
  putBool("radarIdle", "radar_idle_enabled");
#endif
  if (!s["radar_sweep_interval_seconds"].isNull()) preferences.putUChar("radarSweepSec", constrain(s["radar_sweep_interval_seconds"].as<int>(), 0, 10));
  if (hasSweepStyle) preferences.putBool("radarSweepLine", restoredSweepLine);
  if (!s["radar_sweep_duration_ms"].isNull()) preferences.putUShort("radarSweepMs", RadarSweep::duration(s["radar_sweep_duration_ms"].as<int>()));
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  if (hasIdleRadar) preferences.putUChar("idleRadar", restoredIdleRadar);
  if (hasRadarLabels) preferences.putUChar("radarLabels", restoredRadarLabels);
  if (hasLayout) preferences.putUChar("largeLayout", restoredLayout);
#endif
  putBool("routesOn", "routes_enabled"); putBool("routeFallback", "adsbdb_fallback");
  putBool("hideSport", "hide_sport_aircraft"); putBool("altFilter", "altitude_filter");
  if (!s["maximum_altitude_ft"].isNull()) preferences.putInt("maxAltFt", constrain(s["maximum_altitude_ft"].as<int>(), 1000, 100000));
#if FLIGHTWALL_HAS_MATRIX
  if (hasPageProfile) preferences.putBool("simplePages", restoredSimplePages);
  putBool("bootIp", "boot_show_ip");
  putBool("matrixNarrow", "matrix_reduced_width");
  putBool("matrixRotate", "matrix_rotation_180");
  putBool("orientInvert", "matrix_auto_invert");
  if (hasOrientation) {
    preferences.putUChar("orientMode", restoredOrientation);
    if (restoredOrientation != AutoMatrixOrientation::Auto)
      preferences.putBool("matrixRotate", restoredOrientation == AutoMatrixOrientation::Rotated);
  } else if (!s["matrix_rotation_180"].isUnbound()) {
    preferences.putUChar("orientMode", s["matrix_rotation_180"].as<bool>() ? AutoMatrixOrientation::Rotated : AutoMatrixOrientation::Normal);
  }
  putBool("brightButtons", "brightness_buttons_enabled");
  putString("customText", "custom_text");
  if (!s["custom_scroll_speed"].isNull()) preferences.putUChar("customSpd", constrain(s["custom_scroll_speed"].as<int>(), 0, 2));
  putBool("smooth", "smooth_transitions");
  if (s["pages"].is<JsonArrayConst>()) {
    uint8_t page = 0;
    for (JsonObjectConst item : s["pages"].as<JsonArrayConst>()) {
      if (page >= PAGE_COUNT) break;
      preferences.putBool(("p" + String(page) + "On").c_str(), item["enabled"] | true);
      preferences.putUInt(("p" + String(page) + "Ms").c_str(), constrain(item["duration_ms"] | 5000U, 2000U, 60000U));
      preferences.putUChar(("order" + String(page)).c_str(), constrain(item["order"] | page, 0, PAGE_COUNT - 1));
      ++page;
    }
  }
#endif
  xSemaphoreGive(preferencesMutex);
  settingsWriteInProgress = false;
  webServer.send(200, "text/plain; charset=utf-8",
                 uiText("Konfiguration wiederhergestellt. Neustart…",
                        "Configuration restored. Restarting…"));
  manualRebootAt = millis() + 1500;
}


String unknownCodesText(bool airports) {
  const size_t count = airports ? unknownAirportCount() : unknownAirlineCount();
  String text;
  for (size_t index = 0; index < count; ++index) {
    if (index) text += ", ";
    text += airports ? unknownAirportAt(index) : unknownAirlineAt(index);
  }
  return text.length() ? text : uiText("keine", "none");
}


String unknownCodesJson(bool airports) {
  const size_t count = airports ? unknownAirportCount() : unknownAirlineCount();
  String json = "[";
  for (size_t index = 0; index < count; ++index) {
    if (index) json += ',';
    json += "\"" + jsonEscape(airports ? unknownAirportAt(index)
                                         : unknownAirlineAt(index)) + "\"";
  }
  return json + "]";
}


String ageText(uint32_t timestamp) {
  return timestamp ? String((millis() - timestamp) / 1000) +
                         uiText(" s zuvor", " s ago")
                   : uiText("nie", "never");
}


String numberOrDash(float value, uint8_t decimals = 1) {
  if (isnan(value)) return "-";
  String text(value, static_cast<unsigned int>(decimals));
  text.trim();
  return text;
}


String jsonNumberOrNull(float value, uint8_t decimals) {
  if (isnan(value)) return "null";
  String text(value, static_cast<unsigned int>(decimals));
  text.trim();
  return text;
}


WeatherSnapshot captureWeatherSnapshot() {
  WeatherSnapshot snapshot;
  if (weatherMutex && xSemaphoreTake(weatherMutex, pdMS_TO_TICKS(20)) == pdTRUE) {
    snapshot = sharedWeatherSnapshot;
    xSemaphoreGive(weatherMutex);
  }
  const uint32_t now = millis();
  const bool sameContext = snapshot.epoch == weatherTrendEpoch.load(std::memory_order_relaxed);
  for (unsigned i = 0; i < 3; ++i) {
    const uint32_t ttl = snapshot.sources[i] == WeatherFallback::Bme280 ? 15000U : 900000U;
    if (!WeatherFallback::fresh(snapshot.updated[i], now, ttl)) {
      snapshot.values[i] = NAN;
      snapshot.trends[i] = {};
    } else if (!sameContext) snapshot.trends[i] = {};
  }
  return snapshot;
}

PsramBuffer weatherDisplayJson() {
  const WeatherSnapshot snapshot = captureWeatherSnapshot();
  PsramBuffer json;
  json += "{";
  constexpr const char *fields[] = {"temperature_c", "humidity_percent", "pressure_hpa"};
  constexpr const char *trends[] = {"temperature_trend", "humidity_trend", "pressure_trend"};
  const uint32_t now = millis();
  for (unsigned i = 0; i < 3; ++i) {
    if (i) json += ',';
    json += "\"" + String(fields[i]) + "\":" + jsonNumberOrNull(snapshot.values[i]);
    json += ",\"" + String(trends[i]) + "\":{\"direction\":\"";
    json += WeatherTrends::name(snapshot.trends[i].direction);
    json += "\",\"change\":" + jsonNumberOrNull(snapshot.trends[i].change);
    json += ",\"per_hour\":" + jsonNumberOrNull(snapshot.trends[i].perHour);
    json += ",\"window_minutes\":" + String(i == 2 ? 60 : 15);
    json += ",\"source\":\"" + String(WeatherFallback::name(snapshot.sources[i])) + "\"";
    json += ",\"age_seconds\":";
    json += snapshot.updated[i] ? String((now - snapshot.updated[i]) / 1000) : String("null");
    json += '}';
  }
  json += ",\"trend_storage_bytes\":" + String(weatherTrendHistory.allocatedBytes());
  json += ",\"trend_allocation_failures\":" + String(weatherTrendHistory.allocationFailures()) + "}";
  return json;
}

PsramBuffer windWarningJson() {
  const auto w=windWarningSnapshot();
  PsramBuffer json("{\"enabled\":");json+=w.enabled?"true":"false";
  json+=",\"active\":";json+=w.active?"true":"false";
  json+=",\"threshold_kph\":";json+=String(w.threshold);
  json+=",\"peak_kph\":";json+=jsonNumberOrNull(w.peak);
  json+=",\"gust_kph\":";json+=jsonNumberOrNull(w.gust);
  json+=",\"direction_degrees\":";if(isfinite(w.direction))json+=String(static_cast<unsigned>(roundf(w.direction))%360);else json+="null";
  json+=",\"direction_compass\":\"";if(isfinite(w.direction))json+=weatherCompassDirection(w.direction);json+='"';
  json+=",\"remaining_seconds\":";json+=String(w.remainingSeconds);json+='}';return json;
}

String weatherTrendText(unsigned index) {
  const auto trend = captureWeatherSnapshot().trends[index];
  if (trend.direction == WeatherTrends::Unavailable) return "";
  const char *arrow = trend.direction == WeatherTrends::Rising ? "↑" :
      trend.direction == WeatherTrends::Falling ? "↓" : "→";
  const char *text = trend.direction == WeatherTrends::Rising ? uiText("steigt", "rising") :
      trend.direction == WeatherTrends::Falling ? uiText("fällt", "falling") : uiText("stabil", "stable");
  String result = " · " + String(arrow) + " " + text;
  if (index == 2) result += " " + String(trend.perHour, 1) + " hPa/h";
  return result;
}

String climateSourceText(unsigned index) {
  String text=WeatherFallback::name(resolvedClimate.sources[index]);
  if(resolvedClimate.updated[index])text+=" / "+ageText(resolvedClimate.updated[index]);
  return text;
}

const char *moldRiskText() {
  if(outdoorClimateInUse.load(std::memory_order_relaxed))return "N/A";
  switch (moldRiskLevel) {
    case MoldRiskLevel::Normal: return uiText("unauffällig", "low");
    case MoldRiskLevel::Elevated: return uiText("erhöht", "elevated");
    case MoldRiskLevel::High: return uiText("hoch", "high");
    default: return uiText("nicht verfügbar", "unavailable");
  }
}


const char *moldRiskCssClass() {
  if(outdoorClimateInUse.load(std::memory_order_relaxed))return "neutral";
  switch (moldRiskLevel) {
    case MoldRiskLevel::Normal: return "ok";
    case MoldRiskLevel::Elevated: return "warn";
    case MoldRiskLevel::High: return "bad";
    default: return "off";
  }
}


String elevatedHumidityDurationText() {
  if (!elevatedHumiditySince) return uiText("keine", "none");
  const uint32_t elapsedMinutes =
      (millis() - elevatedHumiditySince) / 60000UL;
  return String(elapsedMinutes) + " min";
}


String currentNetworkIpText() {
  if (WiFi.status() == WL_CONNECTED) return WiFi.localIP().toString();
  if (wifiSetupAccessPointActive) return WiFi.softAPIP().toString();
  return "-";
}


String wifiSignalQualityText() {
  if (WiFi.status() != WL_CONNECTED)
    return uiText("getrennt", "disconnected");
  const int32_t rssi = WiFi.RSSI();
  const char *quality = rssi >= -55 ? uiText("sehr gut", "excellent")
                        : rssi >= -67 ? uiText("gut", "good")
                        : rssi >= -75 ? uiText("ausreichend", "fair")
                                      : uiText("schwach", "weak");
  return String(rssi) + " dBm · " + quality;
}


template<typename Text>
void translateWebPageToEnglish(Text &html) {
  if (!uiEnglish) return;
  struct Translation { const char *de; const char *en; };
  static const Translation translations[] = {
    {"lang='de'", "lang='en'"},
    {"lang=\"de\"", "lang=\"en\""},
    {"ADS-B-Adresse Quelle", "ADS-B address source"},
    {"Nur die ausgewählte Quelle wird abgefragt. Quelle 2 darf unkonfiguriert bleiben. Der Radius von adsb.fi wird automatisch aus dem Anzeigeradius berechnet.", "Only the selected source is queried. Source 2 may remain unconfigured. The adsb.fi radius is calculated automatically from the display radius."},
    {"MQTT-Klimawerte sind Außenwerte: Schimmelrisiko N/A. Lokale BME280-Werte haben Vorrang. Der MQTT-Stationsdruck wird mit der Höhe der Wetterstation auf Meereshöhe reduziert. Regen wird von cm in mm umgerechnet. Ein leeres Passwortfeld behält das gespeicherte Passwort bei.", "Rain is converted from cm to mm for display. An empty password field keeps the saved password."},
    {"WLAN-Zugang", "Wi-Fi access"},
    {"Aktuelle Netzwerkadresse", "Current network address"},
    {"Verbindungsstatus", "Connection status"},
    {"Verbundenes WLAN", "Connected Wi-Fi"},
    {"Gespeichertes WLAN", "Stored Wi-Fi"},
    {"IP-Adresse", "IP address"},
    {"Gateway / Router", "Gateway / router"},
    {"Subnetzmaske", "Subnet mask"},
    {"DNS-Server", "DNS server"},
    {"WLAN-Kanal", "Wi-Fi channel"},
    {"MAC-Adresse", "MAC address"},
    {"Hostname", "Hostname"},
    {"WLAN-Name (SSID)", "Wi-Fi name (SSID)"},
    {"WLANs suchen", "Scan for Wi-Fi networks"},
    {"Erkannte WLANs", "Detected Wi-Fi networks"},
    {"WLAN auswählen …", "Select Wi-Fi network…"},
    {"Suche läuft …", "Scanning…"},
    {"Keine WLANs gefunden.", "No Wi-Fi networks found."},
    {"WLAN-Suche fehlgeschlagen.", "Wi-Fi scan failed."},
    {" WLANs gefunden", " Wi-Fi networks found"},
    {" · aktuell", " · current"},
    {"Neues WLAN-Passwort", "New Wi-Fi password"},
    {"Offenes WLAN ohne Passwort", "Open Wi-Fi network without a password"},
    {"Ein leeres Passwortfeld behält das gespeicherte WLAN-Passwort bei. Änderungen werden nach einem automatischen Neustart aktiv.", "An empty password field keeps the stored Wi-Fi password. Changes take effect after an automatic restart."},
    {"Falls keine Verbindung möglich ist, startet das Einrichtungsnetz", "If no connection is possible, the setup network starts"},
    {"Einrichtungsnetz", "Setup network"},
    {"WLAN-Name", "Wi-Fi name"},
    {"Firmware-Updates", "Firmware updates"},
    {"Neues OTA-Passwort", "New OTA password"},
    {"OTA deaktivieren", "Disable OTA"},
    {"Mindestens acht Zeichen. Ein leeres Feld behält das gespeicherte OTA-Passwort bei. Änderungen werden nach einem automatischen Neustart aktiv.", "At least eight characters. An empty field keeps the stored OTA password. Changes take effect after an automatic restart."},
    {"OTA ist konfiguriert.", "OTA is configured."},
    {"OTA ist noch nicht konfiguriert.", "OTA is not configured yet."},
    {"Sprache / Language", "Language / Sprache"},
    {"Deutsch", "German"},
    {"Display eingeschaltet", "Display enabled"},
    {"Wetterdaten anzeigen, wenn kein Flugzeug in der Nähe ist", "Show weather data when no aircraft is nearby"},
    {"Anzeigeradius", "Display radius"},
    {"Standorthöhe über NHN", "Site elevation above sea level"},
    {"Standortprofil", "Site profile"},
    {"Neuer Standort", "New site"},
    {"Änderungen übernehmen", "Apply edits"},
    {"Standort löschen", "Delete site"},
    {"Flughafen-Vorlagen aus den verfügbaren Lookup-Tabellen im Umkreis von 150 km. Höhe prüfen und Blickrichtung für den Aufstellort festlegen. Erst „Einstellungen speichern“ aktiviert Änderungen.", "Airport templates from available lookup tables within 150 km. Check elevation and set the viewing direction for your installation. Only Save settings activates changes."},
    {"Standortbezeichnung (optional)", "Site description (optional)"},
    {"Unter diesem Blickwinkel \"weit\"", "Use \"far\" below this elevation angle"},
    {"Nachtruhe aktiv", "Night mode enabled"},
    {"Display dunkel ab", "Display off from"},
    {"Display wieder aktiv ab", "Display on again at"},
    {"Die Nachtruhe darf über Mitternacht reichen. Gleiche Zeiten deaktivieren die Abdunklung.", "Night mode may span midnight. Equal times disable it."},
    {"Status-LED", "Status LED"}, {">aus<", ">off<"},
    {">schwach<", ">dim<"}, {">normal<", ">normal<"},
    {"Nachtabsenkung aktiv", "Night dimming enabled"},
    {"Absenkung ab", "Dim from"}, {"Normalbetrieb ab", "Normal operation from"},
    {"Grün: normal, Blau: WLAN-Verbindung, Türkis: Setup-WLAN, Orange: ADS-B-Warnung, Violett: Update, Rot: Fehler oder Transpondernotfall. Gelb signalisiert einen Bedienzugriff; regelmäßige Statusabfragen bleiben ruhig.", "Green: normal, blue: Wi-Fi connection, cyan: setup network, orange: ADS-B warning, violet: update, red: error or transponder emergency. Yellow indicates user activity; regular status polling remains quiet."},
    {"Displaytest beenden", "Stop display test"},
    {"Displaytest starten", "Start display test"},
    {"Etwa 23 Sekunden: Matrix-Prüfbilder und alle Typensymbole mit Bedeutung.", "About 23 seconds: matrix test patterns and all type symbols with their meaning."},
    {"Flugzeugdaten", "Aircraft data"}, {"Aktive ADS-B-Quelle", "Active ADS-B source"},
    {"Quelle 1", "Source 1"}, {"Quelle 2", "Source 2"},
    {"Externe Quelle", "External source"},
    {"adsb.fi (externe Quelle)", "adsb.fi (external source)"},
    {"Breitengrad", "Latitude"}, {"Längengrad", "Longitude"}, {"Blickrichtung (Grad)", "Viewing direction (degrees)"},
    {"Sport- und Kleinflugzeuge ausblenden", "Hide sport and light aircraft"},
    {"Flugzeuge oberhalb der Maximalhöhe ausblenden", "Hide aircraft above maximum altitude"},
    {"Maximalhöhe", "Maximum altitude"}, {"Routen über adsb.im ergänzen", "Add routes via adsb.im"},
    {"ADSBDB bei fehlender Route verwenden", "Use ADSBDB when no route is found"},
    {"Routen-Dienst", "Route service"}, {"Routendienst testen", "Test route service"},
    {"ADS-B-Verbindung testen", "Test ADS-B connection"}, {"Notfalltest-Code", "Emergency test code"},
    {"Anzahl Testflugzeuge", "Number of test aircraft"}, {"Notfallanzeige testen", "Test emergency display"},
    {"Test beenden", "Stop test"},
    {"Der Notfalltest läuft höchstens zwei Minuten und verändert keine ADS-B-Daten oder gespeicherten Einstellungen.", "The emergency test runs for no more than two minutes and does not modify ADS-B data or saved settings."},
    {"MQTT-Wetter", "MQTT weather"}, {"Wetterseite in der Ruheanzeige aktivieren", "Enable weather page while idle"},
    {"Benutzer", "User"}, {"Passwort", "Password"}, {"unverändert lassen", "leave unchanged"},
    {"Windrichtung", "Wind direction"}, {"Windgeschwindigkeit", "Wind speed"}, {"Windböen", "Wind gusts"},
    {"Regen heute", "Rain today"},
    {">Zeit<", ">Time<"}, {">Flug<", ">Flight<"},
    {">Typ<", ">Type<"}, {">Klasse<", ">Class<"},
    {"Auswahlbegründung", "Selection reason"},
    {"min. Entfernung", "min. distance"},
    {">Angezeigt<", ">Displayed<"},
    {"JSON herunterladen", "Download JSON"},
    {"CSV herunterladen", "Download CSV"},
    {"Anzeigeseiten", "Display pages"}, {"Sanfte Übergänge", "Smooth transitions"},
    {"Freitext (maximal 128 Zeichen)", "Custom text (maximum 128 characters)"},
    {"Freitext-Scrollgeschwindigkeit", "Custom text scroll speed"}, {">schnell<", ">fast<"},
    {">mittel<", ">medium<"}, {">langsam<", ">slow<"},
    {"Radarspuren (60 Sekunden)", "Radar trails (60 seconds)"},
    {"Dauer eines Umlaufs (Sekunden)", "Sweep duration (seconds)"},
    {"0 beim Intervall schaltet den Umlauf aus. Ist die Dauer länger als das Intervall, läuft der Umlauf ohne Pause.", "An interval of 0 disables the sweep. If duration exceeds the interval, the sweep runs continuously."},
    {"Radar-Umlaufintervall", "Radar sweep interval"}, {"Radar-Umlauf", "Radar sweep"},
    {">Punkt<", ">Dot<"}, {">Strich<", ">Beam<"}, {">Aus<", ">Off<"},
    {"Ein Umlauf dauert etwa 0,8 Sekunden. 0 schaltet ihn aus.", "One sweep takes about 0.8 seconds. 0 disables it."},
    {"Ein leerer Freitext überspringt die Seite automatisch.", "An empty custom text automatically skips the page."},
    {"Dauer (Sekunden)", "Duration (seconds)"}, {"Reihenfolge:", "Order:"}, {"Position ", "Position "},
    {"Helligkeit", "Brightness"}, {"BH1750-Automatik", "BH1750 automatic mode"},
    {"Manuelle Stufe", "Manual level"}, {"Schwelle dunkel", "Dark threshold"},
    {"Schwelle hell", "Bright threshold"}, {"Einstellungen speichern", "Save settings"},
    {"wird automatisch aktualisiert", "updates automatically"}, {"System eingeschränkt", "System degraded"},
    {"MQTT aus", "MQTT off"}, {"MQTT getrennt", "MQTT disconnected"}, {"Sensoren OK", "Sensors OK"},
    {"Sensor prüfen", "Check sensor"}, {"Netzwerk", "Network"}, {"Adresse", "Address"},
    {"WLAN-Neuverbindungen", "Wi-Fi reconnects"}, {"Webserver-Starts", "Web server starts"},
    {"Letzte WLAN-Unterbrechung", "Last Wi-Fi interruption"}, {"Aktuelles Flugzeug", "Current aircraft"},
    {"<span>Flug</span>", "<span>Flight</span>"}, {"Notfallauswahl", "Emergency selection"},
    {"Airline / Typ", "Airline / type"}, {"Entfernung / Höhe", "Distance / altitude"},
    {"Boden-/Flugstatus", "Ground/flight status"},
    {"Radius normal / aktuell", "Normal / current radius"},
    {"ADS-B und Route", "ADS-B and route"}, {"ADS-B-Fehler", "ADS-B error"},
    {"Routenfehler", "Route error"}, {"Routencache wartet auf Flash", "Route cache pending flash write"},
    {"Empfangen / Kandidaten", "Received / candidates"}, {"Letzter Erfolg", "Last success"},
    {"Vertikalbewegung", "Vertical motion"}, {"Routenstatus", "Route status"},
    {"Routenquelle", "Route source"}, {"ADSBDB-Fallback", "ADSBDB fallback"},
    {"Letzter ADS-B-Erfolg", "Last ADS-B success"},
    {"Gefundene Routen gelten sechs Stunden und werden zusätzlich anhand von Position, Höhe und Flugbewegung geprüft. ADSBDB-Routen bleiben nur im RAM. Negative Ergebnisse gelten eine Stunde und erkannte Einsatzrufzeichen 30 Minuten. Unplausible Routen werden verworfen und nicht gespeichert.", "Found routes are valid for six hours and are additionally checked against position, altitude and aircraft motion. ADSBDB routes remain in RAM only. Negative results are valid for one hour and recognised operational callsigns for 30 minutes. Implausible routes are rejected and not stored."},
    {"Gesamten Routencache wirklich löschen?", "Really clear the entire route cache?"},
    {"Diesen Cacheeintrag löschen?", "Delete this cache entry?"},
    {"Aktuelle Route neu laden", "Refresh current route"},
    {"Gesamten Cache löschen", "Clear entire cache"},
    {"Der Routencache ist leer.", "The route cache is empty."},
    {"Routencache", "Route cache"}, {"Callsign", "Callsign"},
    {"Quelle", "Source"}, {"Alter", "Age"}, {"Speicher", "Storage"}, {"Aktionen", "Actions"},
    {"Neu laden", "Refresh"}, {"Löschen", "Delete"},
    {"nicht gefunden", "not found"}, {"gefunden", "found"},
    {"wartet", "pending"}, {"abgelaufen", "expired"},
    {"Startanzeige", "Startup display"},
    {"IP-Adresse beim Start anzeigen", "Show IP address at startup"},
    {"Matrixbreite", "Matrix width"},
    {"Defekte rechte Spalten ausblenden (125 Pixel)", "Exclude faulty right columns (125 pixels)"},
    {"Die drei rechten Spalten bleiben schwarz. Die Matrixinhalte verwenden 125 statt 128 Pixel; die Webanzeige bleibt unverändert.", "The three right columns remain black. Matrix content uses 125 instead of 128 pixels; the web display is unchanged."},
    {"Konfiguration", "Configuration"}, {"Standort / Blickrichtung", "Location / viewing direction"},
    {"Höhenfilter", "Altitude filter"}, {"Kleinflugzeugfilter", "Light aircraft filter"},
    {"Wetteranzeige", "Weather display"}, {"Übersetzungstabellen", "Translation tables"},
    {"Unbekannte Flughäfen", "Unknown airports"}, {"Unbekannte Airlines", "Unknown airlines"},
    {"Technische Diagnose", "Technical diagnostics"}, {"Diagnose", "Diagnostics"},
    {"ADS-B-Quelle", "ADS-B source"}, {"Letzter ADS-B-Versuch", "Last ADS-B attempt"},
    {"Letzter Versuch", "Last attempt"}, {"Anzeige aktualisiert", "Display updated"},
    {"ADS-B-Zeitstempel", "ADS-B timestamp"}, {"Erstellt", "Built"},
    {"Laufzeit", "Uptime"}, {"Freier RAM", "Free RAM"},
    {"ESP32-S3-Chiptemperatur", "ESP32-S3 chip temperature"},
    {"Letzte Display-Aktualisierung", "Last display update"}, {"Empfangene Flugzeuge", "Received aircraft"},
    {"Geeignete Flugzeuge", "Eligible aircraft"}, {"Wetter und Sensoren", "Weather and sensors"},
    {"Umgebungstemperatur", "Ambient temperature"}, {"Relative Feuchte", "Relative humidity"},
    {"Schimmelrisiko", "Mold risk"}, {"Taupunkt", "Dew point"},
    {"Kritische Oberflächentemperatur", "Critical surface temperature"},
    {"Dauer erhöhter Feuchte", "Elevated humidity duration"},
    {"Oberflächen unterhalb dieses Werts können 80 % relative Feuchte erreichen.", "Surfaces below this value may reach 80% relative humidity."},
    {"Luftdruck auf Meereshöhe", "Sea-level pressure"}, {"Stationsdruck (Messwert)", "Station pressure (raw BME280)"},
    {"Wetterdaten-Ruheanzeige", "Idle weather display"}, {"Letzte MQTT-Nachricht", "Last MQTT message"},
    {"MQTT-Server", "MQTT server"}, {"MQTT-Fehler", "MQTT error"}, {"Wind / Richtung", "Wind / direction"},
    {"Matrix-Farbtiefe", "Matrix color depth"}, {"Matrix-Refresh", "Matrix refresh"},
    {"Bildübergabe", "Frame handoff"}, {"Blickgeometrie", "Viewing geometry"},
    {"Lokale Zeit", "Local time"}, {"Nachtruhe", "Night mode"},
    {"Task- und Resetdiagnose", "Task and reset diagnostics"}, {"Netz Core", "Network core"},
    {"MQTT-Verbindung testen", "Test MQTT connection"}, {"MQTT-Stackreserve", "MQTT stack reserve"}, {"Web-Stackreserve", "Web stack reserve"}, {"Stackreserve", "Stack reserve"}, {"Letzter Reset", "Last reset"},
    {"ESP wirklich neu starten?", "Really restart the ESP?"}, {"ESP neu starten", "Restart ESP"},
    {"Web-Display öffnen", "Open web display"}, {"Firmware drahtlos aktualisieren", "Update firmware wirelessly"},
    {"Firmware-Update", "Firmware update"},
    {"UP/DOWN: manuell; beide Tasten: Automatik.", "UP/DOWN: manual; both buttons: automatic."},
    {"Installierte Version", "Installed version"},
    {"PlatformIO-Datei", "PlatformIO file"}, {"auswählen", "select"},
    {"Während des Updates die Stromversorgung nicht trennen.", "Do not disconnect power during the update."},
    {"Prüfen und installieren", "Verify and install"},
    {"Bitte eine .bin-Firmware auswählen.", "Please select a .bin firmware file."},
    {"Ungültige ESP32-Firmware: Dateikopf fehlt.", "Invalid ESP32 firmware: missing image header."},
    {"wirklich installieren?", "really install?"},
    {"Netzwerkfehler während des Uploads.", "Network error during upload."},
    {"Ungültige Antwort des ESP.", "Invalid response from the ESP."},
    {"Upload läuft…", "Upload in progress…"}, {"Warte auf Neustart…", "Waiting for restart…"},
    {"ESP nicht wieder erreichbar.", "ESP did not become reachable again."},
    {"Update abgeschlossen. Version vorher:", "Update complete. Previous version:"}, {", danach:", ", new version:"},
    {"Zurück", "Back"},
    {"aktualisiert ", "updated "}, {"Aktualisierung fehlgeschlagen", "Update failed"},
    {">verbunden /", ">connected /"}, {">verbunden<", ">connected<"},
    {">nicht gefunden<", ">not found<"}, {">getrennt<", ">disconnected<"},
    {">konfiguriert<", ">configured<"}, {">nicht konfiguriert<", ">not configured<"},
    {">keiner<", ">none<"}, {">keine<", ">none<"}, {">aktiv<", ">enabled<"}, {">inaktiv<", ">inactive<"},
    {">ja<", ">yes<"}, {">nein<", ">no<"}, {">bis ", ">up to "},
    {"% / Automatik", "% / automatic"}, {">Automatik<", ">automatic<"},
    {">manuell<", ">manual<"}, {">aus<", ">off<"}, {">warte auf NTP<", ">waiting for NTP<"},
    {" m NHN / weit unter ", " m ASL / far below "}, {"Netz Core 0 / Display Core 1", "Network core 0 / display core 1"},
    {"Netzphase beim Watchdog-Reset", "Network phase at watchdog reset"},
    {"Maximale Netzlaufzeiten", "Maximum network phase durations"},
    {" / aktiv", " / enabled"}, {" / inaktiv", " / inactive"},
    {"toLocaleTimeString('de-DE')", "toLocaleTimeString('en-GB')"}
  };
  for (const auto &translation : translations) html.replace(translation.de, translation.en);
}


void appendDailyJournalStatus(PsramBuffer &html) {
  html += F("<section class='statusCard wide'><h3>");
  html += uiText("Tagesjournal", "Daily journal");
  html += " · " + String(dailyJournalCount) + " / " +
          String(DAILY_JOURNAL_LIMIT) + "</h3>";
  if (!dailyJournalCount) {
    html += "<p class='muted'>" +
            String(uiText("Heute wurde noch kein angezeigtes Flugzeug erfasst.",
                          "No displayed aircraft has been recorded today.")) +
            "</p>";
  } else {
    html += F("<div class='tableScroll'><table class='cacheTable'><thead><tr><th>Zeit</th><th>Flug</th><th>Typ</th><th>Route</th><th>Klasse</th><th>min. CPA</th><th>Auswahlbegründung</th></tr></thead><tbody>");
    const size_t visibleJournalRows =
        min(dailyJournalCount, DAILY_JOURNAL_STATUS_ROWS);
    for (size_t offset = 0; offset < visibleJournalRows; ++offset) {
      const DailyJournalEntry &entry =
          dailyJournal[dailyJournalCount - 1 - offset];
      html += "<tr><td>" + journalTimeText(entry.lastSeen) + "</td><td><b>" +
              journalFlightHtml(entry.flight, entry.hex) +
              "</b></td><td>" + htmlEscape(entry.type) + "</td><td>" +
              htmlEscape(entry.routeCodes.length() ? String(entry.routeCodes) : String("-")) +
              "</td><td>" + htmlEscape(journalClassification(entry)) +
              "</td><td>" + numberOrDash(entry.minimumCpaKm) +
              " km</td><td>" + htmlEscape(entry.selectionReason) + "</td></tr>";
    }
    html += F("</tbody></table></div>");
    if (dailyJournalCount > visibleJournalRows) {
      html += "<p class='muted'>" +
              String(uiText("Neueste ", "Latest ")) +
              String(visibleJournalRows) + uiText(" von ", " of ") +
              String(dailyJournalCount) +
              uiText(" Einträgen angezeigt. Die Downloads enthalten alle Einträge.",
                     " entries shown. Downloads contain all entries.") +
              "</p>";
    }
  }
  if (dailyJournalLimitReached)
    html += "<p class='pill warn'>" +
            String(uiText("Journal-Limit erreicht", "Journal limit reached")) +
            "</p>";
  html += F("<div class='buttonRow'><form class='inlineForm' method='get' action='/journal.json'><button type='submit'>JSON herunterladen</button></form><form class='inlineForm' method='get' action='/journal.csv'><button type='submit'>CSV herunterladen</button></form></div></section>");
}


void appendMqttReportJson(PsramBuffer &json, const MqttReport &report) {
  json += "{\"dns_ok\":";json += report.dnsOk?"true":"false";
  json += ",\"tcp_ok\":";json += report.tcpOk?"true":"false";
  json += ",\"resolved_ip\":\"";json += jsonEscape(report.ip);json += "\"";
  json += ",\"client_id\":\"";json += jsonEscape(report.clientId);json += "\"";
  json += ",\"code\":";json += String(report.code);
  json += ",\"reason\":\"";json += jsonEscape(mqttStateText(report.code));json += "\"";
  json += ",\"dns_ms\":";json += String(report.dnsMs);
  json += ",\"tcp_ms\":";json += String(report.tcpMs);
  json += ",\"connack_ms\":";json += String(report.connackMs);
  json += ",\"pong_count\":";json += String(report.pongs);
  json += ",\"topics\":[";
  for(unsigned i=0;i<MQTT_TOPIC_COUNT;++i){
    if(i)json+=',';
    json+="{\"index\":";json+=String(i);
    json+=",\"suback\":";json+=String(report.subscription[i]);
    json+=",\"received\":";json+=String(report.received[i]);
    json+=",\"valid\":";json+=String(report.valid[i]);
    json+=",\"invalid\":";json+=String(report.invalid[i]);
    json+=",\"last_valid\":";json+=report.lastValid[i]?"true":"false";
    json+=",\"valid_age_seconds\":";json+=report.valid[i]?String((millis()-report.updated[i])/1000):"null";
    json+='}';
  }
  json+="]}";
}

void appendRouteMemoryJson(PsramBuffer &json, const RouteMemorySnapshot &memory) {
  json += PsramBuffer("{\"free_internal_bytes\":") + String(memory.freeInternal) +
          ",\"largest_internal_block_bytes\":" + String(memory.largestInternal) +
          ",\"minimum_internal_bytes\":" + String(memory.minimumInternal) + '}';
}

void appendPersistentTextMemoryJson(PsramBuffer &json) {
  const auto &memory = psramTextMemoryStats();
  json += PsramBuffer("{\"storage\":\"psram\",\"allocated_bytes\":") + String(memory.allocatedBytes) +
          ",\"blocks\":" + String(memory.blocks) +
          ",\"allocation_failures\":" + String(memory.allocationFailures) + '}';
}

void appendTemporaryMemoryJson(PsramBuffer &json) {
  const auto memory=temporaryPsramStats();
  json += PsramBuffer("{\"storage\":\"psram\",\"allocated_bytes\":") +
      String(memory.allocatedBytes) + ",\"peak_bytes\":" + String(memory.peakBytes) +
      ",\"allocation_failures\":" + String(memory.allocationFailures) + '}';
}


void appendRouteRequestJson(PsramBuffer &json, const RouteRequestDiagnostics &d) {
  if (!d.available) { json += "null"; return; }
  char hex[16];
  snprintf(hex, sizeof(hex), "-0x%04lX", static_cast<unsigned long>(0U - static_cast<uint32_t>(d.tlsCode)));
  json += PsramBuffer("{\"source\":\"") + jsonEscape(d.source) +
          "\",\"callsign\":\"" + jsonEscape(d.callsign) +
          "\",\"attempts\":" + String(d.attempts) +
          ",\"started_ms\":" + String(d.startedMs) +
          ",\"age_seconds\":" + String((millis() - d.startedMs) / 1000U) +
          ",\"duration_ms\":" + String(d.durationMs) +
          ",\"http_attempted\":" + String(d.httpAttempted ? "true" : "false") +
          ",\"http_code\":" + String(d.httpCode) +
          ",\"tls_error_code\":" + String(d.tlsCode) +
          ",\"tls_error_hex\":\"" + String(d.tlsCode < 0 ? hex : "") +
          "\",\"tls_error_detail_available\":" + String(d.tlsCode < -1 ? "true" : "false") +
          ",\"tls_error_text\":\"" + jsonEscape(d.tlsMessage) +
          "\",\"entry\":";
  appendRouteMemoryJson(json, d.entry);
  json += ",\"before_request\":";
  appendRouteMemoryJson(json, d.before);
  json += ",\"after_request\":";
  appendRouteMemoryJson(json, d.after);
  json += ",\"after_cleanup\":";
  if (d.cleanupCaptured) appendRouteMemoryJson(json,d.afterCleanup);
  else json += "null";
  json += '}';
}

void appendRouteRequestHtml(PsramBuffer &html, const char *label,
                            const RouteRequestDiagnostics &d) {
  html += "<h4>" + String(label) + "</h4>";
  if (!d.available) {
    html += "<p>" + String(uiText("Noch keine Anfrage", "No request yet")) + "</p>";
    return;
  }
  html += "<p><b>" + htmlEscape(d.source) + " · " + htmlEscape(d.callsign) +
          "</b> · " + String((millis() - d.startedMs) / 1000U) + " s · " +
          String(d.durationMs) + " ms · " + String(d.attempts) +
          " " + uiText("Anfragen", "requests") + "<br>";
  if (!d.httpAttempted)
    html += uiText("HTTP-Anfrage nicht gestartet", "HTTP request not started");
  else
    html += "HTTP " + String(d.httpCode) + " · TLS " + String(d.tlsCode);
  if (d.tlsCode < -1) {
    char hex[16];
    snprintf(hex, sizeof(hex), "-0x%04lX", static_cast<unsigned long>(0U - static_cast<uint32_t>(d.tlsCode)));
    html += " (" + String(hex) + "): " + htmlEscape(d.tlsMessage);
  } else if (d.httpCode < 0) {
    html += " · " + String(uiText("Keine TLS-Details; DNS-/Transport-/HTTP-Fehler möglich",
                                  "No TLS detail; DNS/transport/HTTP failure possible"));
  }
  html += "<br>" + String(uiText("Interner RAM: frei / größter Block (Bytes)",
                                 "Internal RAM: free / largest block (bytes)")) +
          "<br>" + uiText("Vor Vorbereitung: ", "Before preparation: ") +
          String(d.entry.freeInternal) + " / " + String(d.entry.largestInternal) +
          "<br>" + uiText("Vor HTTP: ", "Before HTTP: ") +
          String(d.before.freeInternal) + " / " + String(d.before.largestInternal) +
          "<br>" + uiText("Nach HTTP: ", "After HTTP: ") +
          String(d.after.freeInternal) + " / " + String(d.after.largestInternal) +
          "<br>" + uiText("Nach TLS-Freigabe: ", "After TLS cleanup: ") +
          (d.cleanupCaptured ? String(d.afterCleanup.freeInternal) + " / " +
              String(d.afterCleanup.largestInternal) : String("-")) +
          "<br>" + uiText("Minimum seit Start: ", "Minimum since boot: ") +
          String(d.after.minimumInternal) + "</p>";
}

String lookupStatusJson() {
  return String("{\"storage_ready\":") + (lookupStorageReady() ? "true" : "false") +
      ",\"version\":\"" + jsonEscape(lookupDataVersion()) +
      "\",\"airports\":" + String(lookupAirportCount()) +
      ",\"airlines\":" + String(lookupAirlineCount()) +
      ",\"capacity_bytes\":" + String(lookupStorageCapacity()) +
      ",\"file_bytes\":" + String(lookupStorageSize()) +
      ",\"psram_bytes\":" + String(lookupPsramBytes()) +
      ",\"allocation_failures\":" + String(lookupAllocationFailures()) +
      ",\"last_error\":\"" + jsonEscape(lookupLastError()) + "\"}";
}

void appendLookupStatusHtml(PsramBuffer &html) {
  html += "<section class='statusCard wide'><h3>Lookup " +
      String(uiText("Ergänzungen", "extensions")) + "</h3><p>" +
      htmlEscape(lookupDataVersion()) + " · " + String(lookupAirportCount()) +
      " Airports · " + String(lookupAirlineCount()) + " Airlines · " +
      String(lookupPsramBytes()) + " PSRAM bytes</p><p>" +
      htmlEscape(lookupLastError()) + "</p><a href='/lookups'>" +
      uiText("Lookup-Datei verwalten", "Manage lookup file") + "</a></section>";
}

const char* adsbPacingState(AdsbPacing::Wait state) {
  switch(state){
    case AdsbPacing::Wait::Ready:return "ready";
    case AdsbPacing::Wait::Offline:return "offline";
    case AdsbPacing::Wait::Clock:return "clock";
    case AdsbPacing::Wait::Settling:return "synchronizing";
    case AdsbPacing::Wait::Slot:return "time_slot";
    case AdsbPacing::Wait::RateLimit:return "rate_limit";
    default:return "capacity";
  }
}
void appendAdsbPacingJson(PsramBuffer &json) {
  const auto p=AdsbPeerPacing::snapshot();
  json+="{\"state\":\""+String(adsbPacingState(p.wait))+"\",\"peer_count\":"+String(p.peers)+",\"slot\":"+String(p.slot+1);
  json+=",\"interval_ms\":"+String(p.intervalMs)+",\"wait_ms\":"+String(p.waitMs)+",\"pause_ms\":"+String(p.pauseMs)+",\"backoff_level\":"+String(p.level);
  json+=",\"group\":"+String(p.group)+",\"grants\":"+String(p.grants)+",\"rate_limit_responses\":"+String(p.limited)+",\"shared_pauses\":"+String(p.sharedPauses);
  json+=",\"coordination_stack_free_bytes\":"+String(AdsbPeerPacing::stackFreeBytes())+"}";
}
void appendAdsbPacingHtml(PsramBuffer &html) {
  const auto p=AdsbPeerPacing::snapshot();
  html+="<div class='status'><span>"+String(uiText("adsb.fi-Abfragetakt","adsb.fi request pacing"))+"</span><b>"+
      String(p.peers)+uiText(" Controller · eigenes Zeitfenster "," controllers · own slot ")+String(p.slot+1)+" · "+String(p.intervalMs/1000.0F,1)+" s</b><span>"+
      uiText("Abfragestatus","Request state")+"</span><b>";
  switch(p.wait){
    case AdsbPacing::Wait::RateLimit:html+=uiText("Pause nach HTTP 429: ","Pause after HTTP 429: ")+String((p.pauseMs+999)/1000)+" s";break;
    case AdsbPacing::Wait::Clock:html+=uiText("Wartet auf gültige Uhrzeit","Waiting for valid clock");break;
    case AdsbPacing::Wait::Settling:html+=uiText("Controller stimmen sich ab","Controllers synchronizing");break;
    case AdsbPacing::Wait::Offline:html+=uiText("Lokale Abstimmung nicht erreichbar","Local coordination unavailable");break;
    case AdsbPacing::Wait::Capacity:html+=uiText("Zu viele Controller in der Abfragegruppe","Too many controllers in request group");break;
    default:html+=uiText("Zeitfenster in ","Time slot in ")+String(p.waitMs/1000.0F,1)+" s";
  }
  html+="</b><span>"+String(uiText("Eigene 429 / übernommene Pausen","Own 429 / shared pauses"))+"</span><b>"+String(p.limited)+" / "+String(p.sharedPauses)+"</b></div>";
}

void appendAdsbSourceDiagnosticsJson(PsramBuffer &json) {
  const uint32_t now=millis();
  json += "[";
  for (uint8_t source=0;source<3;++source) {
    const auto &d=adsbSourceDiagnostics[source];
    if (source) json += ",";
    json += "{\"source\":"+String(source+1)+",\"name\":\""+jsonEscape(adsbSourceName(source))+"\"";
    json += ",\"configured\":"; json += adsbSourceConfigured(source)?"true":"false";
    json += ",\"attempts\":"+String(d.attempts)+",\"successes\":"+String(d.successes)+",\"failures\":"+String(d.failures);
    json += ",\"last_attempt_age_seconds\":"; json += d.attempts?String(uint32_t(now-d.lastAttemptMs)/1000):String("null");
    json += ",\"last_success_age_seconds\":"; json += d.successes?String(uint32_t(now-d.lastSuccessMs)/1000):String("null");
    json += ",\"duration_ms\":"+String(d.durationMs)+",\"http_status\":"+String(d.httpStatus);
    json += ",\"accepted\":"; json += d.accepted?"true":"false";
    json += ",\"geographic_rejection\":"; json += d.geographicRejection?"true":"false";
    json += ",\"fresh_positions\":"+String(d.coverage.freshPositions)+",\"positions_in_range\":"+String(d.coverage.positionsInRange);
    json += ",\"nearest_position_km\":"; json += isfinite(d.coverage.nearestKm)?String(d.coverage.nearestKm,1):String("null");
    json += ",\"latitude\":"+String(d.latitude,6)+",\"longitude\":"+String(d.longitude,6)+",\"coverage_radius_km\":"+String(d.radiusKm,1);
    json += ",\"last_error\":";
    if (!d.failures) json += "null";
    else {
      json += "{\"text\":\""+jsonEscape(String(d.lastError))+"\",\"age_seconds\":"+String(uint32_t(now-d.lastErrorMs)/1000);
      json += ",\"http_status\":"+String(d.errorHttpStatus)+",\"geographic_rejection\":";
      json += d.errorGeographic?"true":"false";
      json += ",\"latitude\":"+String(d.errorLatitude,6)+",\"longitude\":"+String(d.errorLongitude,6)+"}";
    }
    json += "}";
  }
  json += "]";
}

void appendAdsbSourceDiagnosticsHtml(PsramBuffer &html) {
  html += "<details id='adsbSourceDiagnosis' class='statusCard wide'><summary>"+
      String(uiText("ADS-B-Quellendiagnose","ADS-B source diagnostics"))+"</summary>";
  appendAdsbPacingHtml(html);
  for (uint8_t source=0;source<3;++source) {
    const auto &d=adsbSourceDiagnostics[source];
    html += "<h4>"+htmlEscape(adsbSourceName(source))+"</h4><div class='status'><span>"+
        uiText("Letzter Abruf","Last request")+"</span><b>";
    html += !adsbSourceConfigured(source)?String(uiText("nicht konfiguriert","not configured")):
        !d.attempts?String(uiText("noch nicht abgefragt","not queried yet")):
        String(d.accepted?uiText("verwendbar","usable"):uiText("fehlgeschlagen / verworfen","failed / rejected"))+" · "+ageText(d.lastAttemptMs)+" · HTTP "+String(d.httpStatus);
    html += "</b><span>"+String(uiText("Abrufe / Erfolge / Fehler","Requests / successes / failures"))+"</span><b>"+
        String(d.attempts)+" / "+String(d.successes)+" / "+String(d.failures)+"</b><span>"+
        uiText("Frische Positionen / im Erfassungsbereich","Fresh positions / in coverage area")+"</span><b>"+
        String(d.coverage.freshPositions)+" / "+String(d.coverage.positionsInRange)+"</b><span>"+
        uiText("Nächste Position / Erfassungsradius","Nearest position / coverage radius")+"</span><b>"+
        (isfinite(d.coverage.nearestKm)?String(d.coverage.nearestKm,1):String("--"))+" / "+String(d.radiusKm,1)+" km</b><span>"+
        uiText("Letzter gespeicherter Fehler","Last recorded error")+"</span><b>";
    if (!d.failures) html += uiText("keiner","none");
    else html += htmlEscape(String(d.lastError))+" · "+ageText(d.lastErrorMs)+" · HTTP "+String(d.errorHttpStatus)+
        "<br>"+uiText("Standort: ","Site: ")+String(d.errorLatitude,6)+" / "+String(d.errorLongitude,6);
    html += "</b></div>";
  }
  html += "<p class='muted'>"+String(uiText(
      "Fehler bleiben auch nach erfolgreichen Abrufen bis zum Neustart oder nächsten Fehler derselben Quelle erhalten. Lokale Ersatzquellen benötigen eine frische Position im Radar-Erfassungsbereich vor den Anzeige-Filtern; ohne Nachweis wird die Antwort verworfen. Ein leerer Feed der bevorzugten Quelle und standortgebundene adsb.fi-Abfragen bleiben zulässig.",
      "Errors survive successful requests until reboot or the next error from the same source. Local fallback feeds need a fresh position in the radar coverage area before display filters; without evidence the response is rejected. Empty preferred feeds and site-scoped adsb.fi queries remain valid."))+"</p></details>";
}

void appendRouteDiagnosticsHtml(PsramBuffer &html) {
  const auto &diagnostics = routeClient.diagnostics();
  html += "<details id='routeDiagnosis' class='statusCard wide'><summary>" +
          String(uiText("Routen-Verbindungsdiagnose", "Route connection diagnostics")) + "</summary>";
  appendRouteRequestHtml(html, uiText("Hauptdienst", "Primary service"), diagnostics.primary);
  appendRouteRequestHtml(html, "ADSBDB", diagnostics.fallback);
  appendRouteRequestHtml(html, uiText("Letzter gespeicherter Fehler", "Last recorded failure"), diagnostics.lastFailure);
  html += "<p class='muted'>" + String(uiText(
      "Messungen vor/nach HTTP und nach TLS-Freigabe, nicht während des Handshakes. Cachetreffer starten keine Messung. Fehler bleiben bis zum Neustart oder nächsten Fehler erhalten.",
      "Measurements before/after HTTP and after TLS cleanup, not during the handshake. Cache hits do not start measurements. Failures are retained until reboot or the next failure.")) + "</p></details>";
}

String numberInputValue(double value, unsigned decimals) {
  char text[48];
  return numericInputText(text, sizeof(text), value, decimals) ? String(text) : String("");
}


bool wifiAccessPointEnabled() {
  return (WiFi.getMode() & WIFI_AP) != 0;
}

const char* wifiModeName() {
  switch (WiFi.getMode()) {
    case WIFI_STA: return "STA";
    case WIFI_AP: return "AP";
    case WIFI_AP_STA: return "AP+STA";
    default: return "OFF";
  }
}


PsramBuffer webPage(bool configurationPage = false, bool includeRouteCache = true) {
  const RouteMemorySnapshot statusMemory = routeMemorySnapshot();
  FlightData statusFlight;
  String statusError;
  uint32_t statusUpdated = 0;
  if (xSemaphoreTake(flightMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    statusFlight = networkFlight;
    statusError = networkLastError;
    statusUpdated = networkLastSuccessfulPoll;
    xSemaphoreGive(flightMutex);
  }
  String statusWindDirection;
  float statusWindSpeed = NAN;
  float statusWindGust = NAN;
  float statusRain = NAN;
  if (xSemaphoreTake(weatherMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
    if (isfinite(windDirectionDegrees))
      statusWindDirection = weatherCompassDirection(windDirectionDegrees);
    statusWindSpeed = windSpeedKph;
    statusWindGust = windGustKph;
    statusRain = rain24Mm;
    xSemaphoreGive(weatherMutex);
  }

  PsramBuffer html;
  // Status and configuration are deliberately separate. Besides making the
  // UI clearer, this keeps a normal status request from assembling the large
  // settings form and keeps automatic refreshes away from user input.
  html.reserve(configurationPage ? 30000 : (includeRouteCache ? 42000 : 34000));
  html += F("<!doctype html><html lang='de'><head><meta charset='utf-8'>");
  html += F("<meta name='viewport' content='width=device-width,initial-scale=1'>");
  html += F("<title>");
  html += DEVICE_NAME;
  if (siteName.length()) html += F(" · %FW_SITE_NAME%");
  html += F("</title><style>");
  html += F("body{font:16px system-ui;background:#10131a;color:#eef2ff;margin:auto;max-width:920px;padding:20px}");
  html += F(".flightAwareLink,.flightAwareLink:visited{color:#7ee7f0;text-decoration:underline;text-underline-offset:2px}.flightAwareLink:hover,.flightAwareLink:focus-visible{color:#fff}.flightAwareLink:focus-visible{outline:2px solid #7ee7f0;outline-offset:3px}");
  html += F("h1{font-size:1.5rem}fieldset{border:1px solid #445;border-radius:10px;margin:14px 0;padding:14px;min-width:0}");
  html += F("label{display:block;margin:12px 0}input[type=number],input[type=text],input[type=password],input[type=url],input[type=time],select,textarea{width:100%;box-sizing:border-box;padding:9px;min-height:42px}input[type=checkbox]{width:auto;min-height:auto}.fieldGrid{display:grid;grid-template-columns:repeat(12,minmax(0,1fr));gap:10px 14px;align-items:end;margin:10px 0}.fieldGrid>label{grid-column:span 6;margin:0;min-width:0}.fieldGrid>.third{grid-column:span 4}.fieldGrid>.quarter{grid-column:span 3}.fieldGrid>.twoThird{grid-column:span 8}.fieldGrid>.threeQuarter{grid-column:span 9}.fieldGrid>.fieldWide{grid-column:1/-1}.fieldGrid .check{align-self:center;padding:9px 0}.buttonRow{display:flex;flex-wrap:wrap;gap:8px;margin:10px 0}.pageSettings{display:grid;grid-template-columns:minmax(0,1fr) minmax(120px,180px);gap:8px 14px;align-items:end;margin:10px 0}.pageSettings label{margin:0}.orderGrid{display:grid;grid-template-columns:repeat(auto-fit,minmax(180px,1fr));gap:10px 14px}.orderGrid label{margin:0}");
  html += F("button{background:#00bcd4;color:#001018;border:0;border-radius:8px;padding:12px 18px;font-weight:bold}.danger{background:#ff8597;color:#24050b}.smallButton{padding:7px 10px;font-size:.82rem}.inlineForm{display:inline;margin:0 4px 0 0}.networkSummary{background:#172533;border:1px solid #31546b;border-radius:10px;padding:11px 13px;margin:0 0 13px;overflow-wrap:anywhere}.networkSummary a{color:#7ee7f0;font-weight:700}.tableScroll{overflow-x:auto}.cacheTable{width:100%;border-collapse:collapse}.cacheTable th,.cacheTable td{text-align:left;padding:8px 6px;border-bottom:1px solid #343d50;vertical-align:top}.cacheTable th{color:#aab;font-size:.8rem}.cacheActions{white-space:nowrap}");
  html += F(".status{display:grid;grid-template-columns:minmax(145px,42%) minmax(0,1fr);gap:7px 14px}.status span{color:#aab}.status b{overflow-wrap:anywhere}.statusNote{grid-column:1/-1;margin:2px 0 5px;line-height:1.35}.statusCards{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:12px}.statusCard{background:#171c26;border:1px solid #343d50;border-radius:12px;padding:14px}.statusCard h3{margin:0 0 12px;font-size:1rem;color:#7ee7f0}.healthbar{display:flex;flex-wrap:wrap;gap:8px;margin:2px 0 14px}.pill{border-radius:999px;padding:7px 11px;font-size:.86rem;font-weight:700}.ok{background:#153b2b;color:#74e3aa}.warn{background:#493c16;color:#ffd166}.bad{background:#4a1f29;color:#ff8597}.off{background:#303541;color:#abb3c3}.wide{grid-column:1/-1}details summary{cursor:pointer;font-weight:700;color:#7ee7f0}details .status{margin-top:12px}.nav{display:flex;flex-wrap:wrap;gap:7px;margin:0 0 18px}.nav a{color:#cbd5e1;text-decoration:none;background:#171c26;border:1px solid #343d50;border-radius:9px;padding:9px 12px;font-weight:700}.nav a.active{color:#06141b;background:#7ee7f0;border-color:#7ee7f0}@media(max-width:650px){body{padding:12px}.fieldGrid>label,.fieldGrid>.third,.fieldGrid>.quarter,.fieldGrid>.twoThird,.fieldGrid>.threeQuarter{grid-column:span 6}.fieldGrid>.fieldWide{grid-column:1/-1}.statusCards{grid-template-columns:1fr}.wide{grid-column:auto}.status{grid-template-columns:1fr}.status b{margin-bottom:7px}}@media(max-width:430px){.fieldGrid>label,.fieldGrid>.third,.fieldGrid>.quarter,.fieldGrid>.twoThird,.fieldGrid>.threeQuarter{grid-column:1/-1}.pageSettings{grid-template-columns:minmax(0,1fr) 112px;gap:8px}.pageSettings label{font-size:.92rem}fieldset{padding:11px}.nav{display:grid;grid-template-columns:1fr 1fr}.nav a{text-align:center;padding:10px 6px}}.muted{color:#aab}</style></head><body>");
  if(configurationPage) html += configUiStyle();
  html += F("<h1>");
  html += DEVICE_NAME;
  html += ' ';
  html += APP_VERSION;
  if (siteName.length()) html += F(" · %FW_SITE_NAME%");
  html += F("</h1><nav class='nav'><a href='/status'");
  if (!configurationPage) html += F(" class='active'");
  html += F(">Status</a><a href='/config'");
  if (configurationPage) html += F(" class='active'");
  html += F(">Konfiguration</a><a href='/display'>FlightWall</a><a href='/update'>Firmware-Update</a></nav>");
  html += flightTrackingUi(uiEnglish);
  if (configurationPage) {
    html += F("<form method='post' action='/save'>");
    html += settingsProfilesUi(uiEnglish);
  html += F("<fieldset><legend>Sprache / Language</legend><div class='fieldGrid'><label class='third'><select name='uiLanguage'>"
            "<option value='de'");
  html += selected(!uiEnglish);
  html += F(">Deutsch</option><option value='en'");
  html += selected(uiEnglish);
  html += F(">English</option></select></label></div></fieldset>");
  html += F("<fieldset><legend>WLAN-Zugang</legend><div class='networkSummary'>Aktuelle Netzwerkadresse: <a href='http://");
  html += currentNetworkIpText();
  html += F("/'>http://");
  html += currentNetworkIpText();
  html += F("/</a> · ");
  html += WiFi.status() == WL_CONNECTED
              ? uiText("verbunden", "connected")
              : (wifiSetupAccessPointActive
                     ? uiText("Einrichtungsnetz aktiv", "setup network active")
                     : uiText("getrennt", "disconnected"));
  html += F("</div><div class='fieldGrid'><label>WLAN-Name (SSID)<input id='wifiSsid' type='text' name='wifiSsid' maxlength='32' value='");
  html += htmlEscape(wifiSsid);
  html += F("' required></label><label>Neues WLAN-Passwort<input type='password' name='wifiPassword' minlength='8' maxlength='63' value='' placeholder='unverändert lassen'></label><label class='fieldWide check'><input type='checkbox' name='wifiOpen' value='1'");
  html += checked(!wifiPassword.length());
  html += F("> Offenes WLAN ohne Passwort</label><label id='wifiScanLabel' class='fieldWide' hidden>Erkannte WLANs<select id='wifiScanResults'><option value='' selected>WLAN auswählen …</option></select></label></div><div class='buttonRow'><button id='wifiScanButton' type='button'>WLANs suchen</button><span id='wifiScanStatus' class='muted' aria-live='polite'></span></div><p class='muted'>Ein leeres Passwortfeld behält das gespeicherte WLAN-Passwort bei. Änderungen werden nach einem automatischen Neustart aktiv.</p><p class='muted'>Falls keine Verbindung möglich ist, startet das Einrichtungsnetz <b>");
  html += htmlEscape(wifiSetupAccessPointSsid.length()
                         ? wifiSetupAccessPointSsid
                         : String(WIFI_SETUP_AP_PREFIX));
  html += F("</b> mit dem Passwort <b>flightwall</b>. Konfiguration: <b>http://192.168.4.1</b></p></fieldset>");
  html += F("<fieldset><legend>Firmware-Updates</legend><div class='fieldGrid'><label>Neues OTA-Passwort<input type='password' name='otaPassword' minlength='8' maxlength='63' value='' placeholder='unverändert lassen'></label><label class='check'><input type='checkbox' name='otaDisable' value='1'> OTA deaktivieren</label></div><p class='muted'>Mindestens acht Zeichen. Ein leeres Feld behält das gespeicherte OTA-Passwort bei. Änderungen werden nach einem automatischen Neustart aktiv.</p><p>");
  if (otaPassword.length() >= 8) {
    html += F("OTA ist konfiguriert. <a href='/update'>Firmware drahtlos aktualisieren</a>");
  } else {
    html += F("OTA ist noch nicht konfiguriert.");
  }
  html += F("</p></fieldset>");
#if FLIGHTWALL_HAS_MATRIX
  html += F("<fieldset><legend>Display</legend><div class='fieldGrid'><label class='check'><input type='checkbox' name='display' value='1'");
  html += checked(displayEnabled);
  html += F("> Display eingeschaltet</label><label class='check'><input type='checkbox' name='environmentIdle' value='1'");
  html += checked(environmentIdleDisplayEnabled);
  html += F("> Wetterdaten anzeigen, wenn kein Flugzeug in der Nähe ist</label>");
  html += "<label class='check fieldWide'><input type='checkbox' name='matrixRain' value='1'" +
      String(checked(matrixRainEnabled.load(std::memory_order_relaxed))) + "> " +
      uiText("Matrix-Regen als Ruhebild", "Matrix rain idle display") + "</label>";
  html += "<p class='muted fieldWide'>" + String(uiText(
      "Ersetzt ohne angezeigtes Flugzeug Wetter und Radar durch grünen Zeichenregen. Nachtruhe und Display-Aus haben Vorrang.",
      "Replaces idle weather and radar with green digital rain. Quiet hours and display off take priority.")) + "</p>";
  html += "<label class='check fieldWide'><input type='checkbox' name='aircraftFinder' value='1'" +
      String(checked(aircraftFinderEnabled.load(std::memory_order_relaxed))) + "> " +
      uiText("Flugzeug-Finder nach Radarklick", "Aircraft finder after radar click") + "</label>";
  const uint32_t board = airportBoardSetting.load(std::memory_order_relaxed);
  html += "<label class='check fieldWide'><input type='checkbox' name='airportBoard' value='1'" +
      String(checked(board & AirportBoard::Enabled)) + "> " +
      uiText("Flughafentafel als Ruheanzeige", "Airport board idle display") + "</label>";
  html += "<label>" + String(uiText("Flughafen für die Tafel", "Airport for the board")) +
      "<input name='airportBoardCode' list='airportBoardAirports' minlength='3' maxlength='4' "
      "pattern='[A-Za-z0-9]{3,4}' value='" + airportBoardCode(board) + "'></label>";
  html += "<label class='check fieldWide'><input type='checkbox' name='christmasIdle' value='1'" +
      String(checked(christmasIdleEnabled.load(std::memory_order_relaxed))) + "> " +
      uiText("Weihnachts-Ruheanzeige", "Christmas idle display") + "</label>";
  html += "<p class='muted fieldWide'>" + String(uiText(
      "Weihnachtsbaum mit funkelnden Lichtern, Schnee sowie Schlitten und Flugzeug im Wechsel. Nur ohne angezeigtes Flugzeug; ersetzt Matrix-Regen, Wetter und Radar. Nachtruhe und Display-Aus haben Vorrang. Standardmäßig aus.",
      "Christmas tree with twinkling lights, snow and alternating sleigh and airplane. Only without a displayed aircraft; replaces Matrix rain, weather and radar. Quiet hours and display off take priority. Disabled by default.")) + "</p>";
  html += "<label class='check fieldWide'><input type='checkbox' name='christmasPterosaur' value='1'" +
      String(checked(christmasPterosaurEnabled.load(std::memory_order_relaxed))) + "> " +
      uiText("Flugsaurier im Weihnachtsmotiv", "Pterosaur in Christmas scene") + "</label>";
  html += "<p class='muted fieldWide'>" + String(uiText(
      "Nur bei aktivierter Weihnachts-Ruheanzeige: Schlitten, Flugzeug und Flugsaurier mit schlagenden Flügeln wechseln sich alle 15 Sekunden ab. Standardmäßig aus; aktiviert Weihnachten nicht automatisch.",
      "Only with Christmas idle display enabled: sleigh, airplane and a flapping pterosaur alternate every 15 seconds. Disabled by default; does not enable Christmas automatically.")) + "</p>";
  html += "<label class='check fieldWide'><input type='checkbox' name='christmasUnicorn' value='1'" +
      String(checked(christmasUnicornEnabled.load(std::memory_order_relaxed))) + "> " +
      uiText("Fliegendes Einhorn", "Flying unicorn") + "</label>";
  html += F("<label class='third'>Status-LED<select name='statusLedBrightness'><option value='0'");
  html += selected(statusLedBrightnessMode == 0);
  html += F(">aus</option><option value='1'");
  html += selected(statusLedBrightnessMode == 1);
  html += F(">schwach</option><option value='2'");
  html += selected(statusLedBrightnessMode == 2);
  html += F(">normal</option></select></label><label class='third'>Anzeigeradius (km)<input type='number' name='radius' min='1' max='100' step='0.5' value='");
  html += numberInputValue(displayRadiusKm, 1);
  html += F("'></label><label class='third'>Standorthöhe über NHN (m)<input type='number' name='observerElevation' min='-500' max='9000' step='1' value='");
  html += numberInputValue(observerElevationM, 0);
  html += F("'></label><label class='third'>Unter diesem Blickwinkel \"weit\" (°)<input type='number' name='farElevation' min='10' max='45' step='1' value='");
  html += numberInputValue(farDirectionElevationDeg, 0);
  html += F("'></label><label class='third check'><input type='checkbox' name='quietHours' value='1'");
  html += checked(quietHoursEnabled);
  html += F("> Nachtruhe aktiv</label><label class='third'>Nachtruhe beginnt um<input type='time' name='quietStart' value='");
  html += minutesAsTime(quietHoursStartMinutes);
  html += F("'></label><label class='third'>Nachtruhe endet um<input type='time' name='quietEnd' value='");
  html += minutesAsTime(quietHoursEndMinutes);
  const bool quietDim = quietMatrixDim.load(std::memory_order_relaxed);
  html += "'></label><label class='third'>" + String(uiText("Anzeige während der Nachtruhe", "Display during quiet hours")) +
      "<select name='quietMatrixMode'><option value='off'" + selected(!quietDim) + ">" +
      uiText("Ganz aus", "Off") + "</option><option value='dim'" + selected(quietDim) + ">" +
      uiText("Niedrigste Helligkeit", "Lowest brightness") + "</option></select></label>";
  html += F("</div><p class='muted'>Die Nachtruhe darf über Mitternacht reichen. Gleiche Zeiten deaktivieren die Abdunklung.</p><button type='submit' formaction='/display-test'>");
  html += (displayTestActive || displayTestCommand == 1) ?
      "Displaytest beenden" : "Displaytest starten";
  html += F("</button><p class='muted'>Etwa 23 Sekunden: Matrix-Prüfbilder und alle Typensymbole mit Bedeutung.</p></fieldset>");
#else
  html += F("<fieldset><legend>Standort und Auswahl</legend><div class='fieldGrid'><label class='third'>Anzeigeradius (km)<input type='number' name='radius' min='1' max='100' step='0.5' value='");
  html += numberInputValue(displayRadiusKm, 1);
  html += F("'></label><label class='third'>Standorthöhe über NHN (m)<input type='number' name='observerElevation' min='-500' max='9000' step='1' value='");
  html += numberInputValue(observerElevationM, 0);
  html += F("'></label><label class='third'>Unter diesem Blickwinkel \"weit\" (°)<input type='number' name='farElevation' min='10' max='45' step='1' value='");
  html += numberInputValue(farDirectionElevationDeg, 0);
  html += F("'></label></div><p class='muted'>Diese Servervariante stellt die Flugdaten über die Weboberfläche und die JSON-APIs bereit; eine HUB75-Matrix wird nicht angesteuert.</p></fieldset>");
  html += F("<fieldset><legend>Status-LED</legend><div class='fieldGrid'><label class='third'>Helligkeit<select name='statusLedBrightness'><option value='0'");
  html += selected(statusLedBrightnessMode == 0);
  html += F(">aus</option><option value='1'");
  html += selected(statusLedBrightnessMode == 1);
  html += F(">schwach</option><option value='2'");
  html += selected(statusLedBrightnessMode == 2);
  html += F(">normal</option></select></label><label class='third check'><input type='checkbox' name='quietHours' value='1'");
  html += checked(quietHoursEnabled);
  html += F("> Nachtabsenkung aktiv</label><label class='third'>Absenkung ab<input type='time' name='quietStart' value='");
  html += minutesAsTime(quietHoursStartMinutes);
  html += F("'></label><label class='third'>Normalbetrieb ab<input type='time' name='quietEnd' value='");
  html += minutesAsTime(quietHoursEndMinutes);
  html += F("'></label></div><p class='muted'>Grün: normal, Blau: WLAN-Verbindung, Türkis: Setup-WLAN, Orange: ADS-B-Warnung, Violett: Update, Rot: Fehler oder Transpondernotfall. Gelb signalisiert einen Bedienzugriff; regelmäßige Statusabfragen bleiben ruhig.</p></fieldset>");
#endif
  html += F("<fieldset><legend>Flugzeugdaten</legend><div class='fieldGrid'><label class='third'>Aktive ADS-B-Quelle<select name='activeAdsbSource'><option value='1'");
  html += selected(activeAdsbSource == 0);
  html += F(">Quelle 1</option><option value='2'");
  html += selected(activeAdsbSource == 1);
  html += F(">Quelle 2</option><option value='3'");
  html += selected(activeAdsbSource == 2);
  html += F(">adsb.fi (externe Quelle)</option></select></label><label class='twoThird check'><input type='checkbox' name='adsbFailover' value='1'");
  html += checked(automaticAdsbFailover);
  html += F("> Automatisch auf eine erreichbare ADS-B-Quelle wechseln</label><label class='fieldWide'>ADS-B-Adresse Quelle 1<input type='url' name='adsbUrl1' maxlength='180' value='");
  html += htmlEscape(adsbUrl1);
  html += F("'></label><label class='fieldWide'>ADS-B-Adresse Quelle 2<input type='url' name='adsbUrl2' maxlength='180' value='");
  html += htmlEscape(adsbUrl2);
  html += F("' placeholder='http://zweiter-empfaenger/data/aircraft.json'></label></div><p class='muted'>Bei aktivem Failover wird nach einem Fehler sofort eine andere konfigurierte Quelle verwendet; die bevorzugte Quelle wird jede Minute erneut geprüft. Quelle 2 darf unkonfiguriert bleiben. Der Radius von adsb.fi wird automatisch aus dem Anzeigeradius berechnet. Daten: <a href='https://adsb.fi/' target='_blank' rel='noopener'>adsb.fi</a>.</p><div class='fieldGrid'><label class='fieldWide'>Standortprofil<select id='siteProfileChoice' aria-label='Standortprofil'></select></label><div class='fieldWide buttonRow'><button type='button' id='siteProfileNew'>Neuer Standort</button><button type='button' id='siteProfileApply'>Änderungen übernehmen</button><button type='button' id='siteProfileDelete'>Standort löschen</button></div></div><input type='hidden' name='siteProfiles' id='siteProfilesData' value=\"%FW_SITE_PROFILES%\"><input type='hidden' id='siteAirportsData' value=\"%FW_SITE_AIRPORTS%\"><p id='siteProfileHint' class='muted' role='status'>Flughafen-Vorlagen aus den verfügbaren Lookup-Tabellen im Umkreis von 150 km. Höhe prüfen und Blickrichtung für den Aufstellort festlegen. Erst „Einstellungen speichern“ aktiviert Änderungen.</p><div class='fieldGrid' id='siteProfileFields'><label class='fieldWide muted'>Standortbezeichnung (optional)<input type='text' name='siteName' maxlength='48' value=\"%FW_SITE_NAME%\"></label><label class='third'>Breitengrad<input type='number' name='siteLat' min='-90' max='90' step='0.000001' value='");
  html += numberInputValue(siteLatitude, 6);
  html += F("'></label><label class='third'>Längengrad<input type='number' name='siteLon' min='-180' max='180' step='0.000001' value='");
  html += numberInputValue(siteLongitude, 6);
  html += F("'></label><label class='third'>Blickrichtung (Grad)<input type='number' name='viewHeading' min='0' max='359' step='1' value='");
  html += numberInputValue(viewHeading, 0);
  html += F("'></label><label class='check'><input type='checkbox' name='hideSport' value='1'");
  html += checked(hideSportAircraft);
  html += F("> Sport- und Kleinflugzeuge ausblenden</label><label class='check'><input type='checkbox' name='altitudeFilter' value='1'");
  html += checked(altitudeFilterEnabled);
  html += F("> Flugzeuge oberhalb der Maximalhöhe ausblenden</label><label class='third'>Maximalhöhe (ft)<input type='number' name='maximumAltitude' min='1000' max='100000' step='500' value='");
  html += String(maximumAltitudeFt);
  html += F("'></label><label class='twoThird check'><input type='checkbox' name='routesEnabled' value='1'");
  html += checked(routesEnabled);
  html += F("> Routen über adsb.im ergänzen</label><label class='twoThird check'><input type='checkbox' name='adsbDbFallback' value='1'");
  html += checked(adsbDbFallbackEnabled);
  html += F("> ADSBDB bei fehlender Route verwenden</label><label class='fieldWide'>Routen-Dienst<input type='url' name='routeUrl' maxlength='180' value='");
  html += htmlEscape(routeUrl);
  html += F("'></label><label class='third'>Test-Callsign<input type='text' name='routeTestCallsign' maxlength='10' value=\"%FW_ROUTE_TEST_CALLSIGN%\"></label></div>"
            "<div class='buttonRow'><button type='submit' formaction='/test-route'>Routendienst testen</button>"
            "<button type='submit' formaction='/test-adsb'>ADS-B-Verbindung testen</button></div>"
            "<hr><div class='fieldGrid'><label>Notfalltest-Code<select name='emergencyTestCode'>"
            "<option value='7700'>7700 Emergency</option>"
            "<option value='7600'>7600 Radio</option>"
            "<option value='7500'>7500 Hijack</option></select></label>"
            "<label>Anzahl Testflugzeuge<select name='emergencyTestCount'>"
            "<option value='1'>1</option><option value='2'>2</option>"
            "<option value='3'>3</option></select></label></div>"
            "<div class='buttonRow'><button type='submit' formaction='/test-emergency'>Notfallanzeige testen</button>"
            "<button type='submit' formaction='/stop-emergency-test'>Test beenden</button></div>"
            "<p class='muted'>Der Notfalltest läuft höchstens zwei Minuten und verändert keine ADS-B-Daten oder gespeicherten Einstellungen.</p></fieldset>");
  html += "<fieldset><legend>MQTT-Wetter</legend><div class='fieldGrid'><label class='check'><input type='checkbox' name='windWarning' value='1'";
  html += checked(windWarningEnabled.load(std::memory_order_relaxed));
  html += "> " + String(uiText("Windwarnung aktivieren","Enable wind warning")) + "</label><label>" + String(uiText("Böen-Grenzwert (km/h)","Gust threshold (km/h)")) + "<input type='number' name='windWarningThreshold' min='1' max='300' step='1' value='" + String(windWarningThreshold.load(std::memory_order_relaxed)) + "'></label></div><p class='muted'>" + String(uiText("Zehn Minuten ab der letzten neuen Böe am oder über dem Grenzwert. Verwendet die Topics für Windböen und Windrichtung auch ohne Wetteranzeige. Die Richtung ist aktuell, nicht zwingend die der Höchstböe; nach 15 Minuten ohne gültigen Wert wird sie als unbekannt angezeigt. Retained-Nachrichten lösen keine Warnung aus. Das Topic muss aktuelle Böen der Messperiode liefern, kein Tagesmaximum. Nachtruhe und Transpondernotfälle behalten Vorrang.","Ten minutes from the last new gust at or above the threshold. Uses gust and wind direction topics even without weather display. Direction is current, not necessarily that of the peak gust; after 15 minutes without a valid value it is shown as unknown. Retained messages do not trigger warnings. Supply current measurement-period gusts, not daily maxima. Quiet hours and transponder emergencies retain priority.")) + "</p>";
  html += F("<div class='fieldGrid'><label class='fieldWide check'><input type='checkbox' name='mqttWeather' value='1'");
  html += checked(mqttWeatherEnabled);
  html += F("> Wetterseite in der Ruheanzeige aktivieren</label><label class='threeQuarter'>Mosquitto-Server<input type='text' name='mqttHost' maxlength='96' value='");
  html += htmlEscape(mqttHost);
  html += F("'></label><label class='quarter'>Port<input type='number' name='mqttPort' min='1' max='65535' value='");
  html += String(mqttPort);
  html += F("'></label><label>Benutzer<input type='text' name='mqttUser' maxlength='64' value='");
  html += htmlEscape(mqttUser);
  html += F("'></label><label>Passwort<input type='password' name='mqttPassword' maxlength='96' value='' placeholder='unverändert lassen'></label>");
  html += F("<label>Windrichtung<input type='text' name='windDirectionTopic' maxlength='128' value='");
  html += htmlEscape(windDirectionTopic);
  html += F("'></label><label>Windgeschwindigkeit (km/h)<input type='text' name='windSpeedTopic' maxlength='128' value='");
  html += htmlEscape(windSpeedTopic);
  html += F("'></label><label>Windböen (km/h)<input type='text' name='windGustTopic' maxlength='128' value='");
  html += htmlEscape(windGustTopic);
  html += F("'></label><label>Regen heute (cm)<input type='text' name='rainTopic' maxlength='128' value='");
  html += htmlEscape(rainTopic);
  html += F("'></label><label>Außentemperatur (°C)<input type='text' name='mqttTemperatureTopic' maxlength='128' value='");
  html += htmlEscape(mqttTemperatureTopic);
  html += F("'></label><label>Außenfeuchte (%)<input type='text' name='mqttHumidityTopic' maxlength='128' value='");
  html += htmlEscape(mqttHumidityTopic);
  html += F("'></label><label>Stationsdruck (hPa)<input type='text' name='mqttPressureTopic' maxlength='128' value='");
  html += htmlEscape(mqttPressureTopic);
  html += F("'></label><label>Außentaupunkt (°C)<input type='text' name='mqttDewPointTopic' maxlength='128' value='");
  html += htmlEscape(mqttDewPointTopic);
  html += F("'></label><label>Höhe der MQTT-Wetterstation (m NHN)<input type='number' name='mqttWeatherElevation' min='-500' max='9000' step='1' value='");
  html += String(mqttWeatherElevationM,0);

  html += F("'></label></div><p class='muted'>Regen wird für die Anzeige von cm in mm umgerechnet. Ein leeres Passwortfeld behält das gespeicherte Passwort bei. Der Test speichert keine Einstellungen und funktioniert auch bei deaktivierter Wetteranzeige.</p><button type='submit' formaction='/test-mqtt'>MQTT-Verbindung testen</button></fieldset>");
  html += F("<fieldset><legend>Radar</legend><label class='check'><input type='checkbox' name='radarTrails' value='1'");
  html += checked(radarTrailsEnabled);
  html += F("> Radarspuren (60 Sekunden)</label>");
  html += "<label class='check'><input type='checkbox' name='radarHideGround' value='1'";
  html += checked(radarHideGround.load(std::memory_order_relaxed));
  html += "> " + String(uiText("Bodenverkehr im Radar ausblenden", "Hide ground traffic in radar")) + "</label><p class='muted'>" +
      String(uiText("Blendet Bodenziele samt Spuren im Matrix- und Webradar aus, auch ausgewählte und besondere Ziele. Nur das Radar wird gefiltert; Flugzeugauswahl, Journale und Notfallanzeige bleiben unverändert.",
      "Hides ground targets and their trails in the matrix and web radar, including selected and special targets. Only radar is filtered; aircraft selection, journals and emergency display are unchanged.")) + "</p>";
#if FLIGHTWALL_HAS_MATRIX
  html += "<label class='check'><input type='checkbox' name='radarShowRadius' value='1'";
  html += checked(radarShowRadius.load(std::memory_order_relaxed));
  html += "> " + String(uiText("Radius im Radar anzeigen", "Show radius in radar")) + "</label><p class='muted'>" +
      String(uiText("Zeigt den eingestellten Suchradius klein und grau rechts unten auf der LED-Matrix, z. B. 10 km. Bei Flugnummern in der Fußzeile steht der Radius darüber.",
                    "Shows the configured search radius in small gray text at the bottom right of the LED matrix, e.g. 10 km. With callsigns in the footer, the radius sits above them.")) + "</p>";
#endif
#if FLIGHTWALL_HAS_MATRIX
  html += "<label>" + String(uiText("Seitenprofil", "Page profile")) + "<select name='matrixPageProfile'>";
  html += "<option value='classic'" + selected(!matrixSimplePages.load(std::memory_order_relaxed)) + ">" + String(uiText("Bisherige Seiten", "Existing pages")) + "</option>";
  html += "<option value='simple'" + selected(matrixSimplePages.load(std::memory_order_relaxed)) + ">" + String(uiText("Vereinfacht: Beobachten, Informationen, Radar", "Simplified: observe, information, radar")) + "</option></select></label>";
#endif
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  html += "<label>" + String(uiText("128×64-Anordnung", "128×64 layout")) + "<select name='matrixLayout'>";
  for (uint8_t layout = 0; layout <= LargeMatrixLayout::Full; ++layout) {
    html += "<option value='" + String(LargeMatrixLayout::name(layout)) + "'" +
        selected(matrixLargeLayout.load(std::memory_order_relaxed) == layout) + ">" +
        String(layout == LargeMatrixLayout::Full ? uiText("Vollbildseiten und Radar im Wechsel", "Full pages alternating with radar") :
          uiText("Geteilt: Informationen oben, Radar unten", "Split: information above, radar below")) + "</option>";
  }
  html += "</select></label><p class='muted'>" + String(uiText(
      "Vollbild zeigt nach jeder aktivierten Informationsseite ein Radar über die gesamte Höhe. Dessen Dauer ist unter Radarseite einstellbar; die Radar-Checkbox wird dabei nicht benötigt. Reihenfolge und Auswahl der Informationsseiten bleiben erhalten.",
      "Full layout inserts a full-height radar after every enabled information page. Use the radar page duration; its checkbox is not required. Information page order and selection stay unchanged.")) + "</p>";
  html += "<label>" + String(uiText("Flugnummern im Vollbild-Ruheradar", "Callsigns in full-height idle radar")) + "<select name='matrixRadarLabels'>";
  for (uint8_t layout = IdleRadarLabels::Footer; layout <= IdleRadarLabels::Sidebar; ++layout) {
    html += "<option value='" + String(IdleRadarLabels::layoutName(layout)) + "'" +
        selected(matrixRadarLabels.load(std::memory_order_relaxed) == layout) + ">" +
        String(layout == IdleRadarLabels::Sidebar ? uiText("Flugnummern links", "Callsigns on the left") :
          uiText("Flugnummern unten (Standard)", "Callsigns below (default)")) + "</option>";
  }
  html += "</select></label><p class='muted'>" + String(uiText(
      "Nur im Vollbildradar ohne angezeigtes Flugzeug: links bis zu sieben Flugnummern mit zwei Pixel Abstand und der Radarkreis nach rechts versetzt, oder die bisherige Fußzeile. Kreisdurchmesser und Maßstab bleiben gleich. Die geteilte Ansicht bleibt unverändert.",
      "Only in full-height radar without a displayed aircraft: up to seven callsigns on the left with two-pixel spacing with the circle shifted right, or the existing footer. Circle diameter and scale stay the same. Split view is unchanged.")) + "</p>";
  html += "<label>" + String(uiText("Radar ohne angezeigtes Flugzeug", "Radar without displayed aircraft")) + "<select name='matrixIdleRadar'>";
  for (uint8_t mode = 0; mode <= RadarIdle::Full; ++mode) {
    const char* label = mode == RadarIdle::Off ? uiText("Aus (nur Betriebspunkt)", "Off (activity pixel only)") :
        mode == RadarIdle::Full ? uiText("Volle Höhe", "Full height") : uiText("Automatisch / untere Hälfte", "Automatic / lower half");
    html += "<option value='" + String(RadarIdle::name(mode)) + "'" +
            selected(matrixIdleRadar.load(std::memory_order_relaxed) == mode) + ">" + label + "</option>";
  }
  html += "</select></label><p class='muted'>" + String(uiText(
      "Gilt ohne anzeigbares Flugzeug. Automatisch zeigt Wetter oben und Radar unten; bei abgewählter Wetter-Ruheanzeige füllt das Radar den Bildschirm. Aus und volle Höhe haben weiterhin Vorrang. Bei einem Flug gilt wieder die gewählte 128×64-Anordnung.",
      "Applies without an eligible aircraft. Automatic shows weather above the lower radar; disabling idle weather makes the radar full height. Off and full height still take priority. With an aircraft, the selected 128×64 layout resumes.")) + "</p>";
#elif FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32
  html += "<label class='check'><input type='checkbox' name='radarIdleEnabled' value='1'";
  html += checked(radarIdleEnabled.load(std::memory_order_relaxed));
  html += "> " + String(uiText("Radar ohne angezeigtes Flugzeug", "Radar without displayed aircraft")) + "</label><p class='muted'>" + String(uiText(
      "Unabhängig von der Radarseite während der Flugzeuganzeige. Ohne Flugzeug im Anzeigeradius und bei abgewählter Wetter-Ruheanzeige wird Radar nur mit dieser Option angezeigt. Aus bleibt das Display bis auf den Betriebspunkt leer; Matrix-Regen hat weiterhin Vorrang, Nachtruhe bleibt dunkel.",
      "Independent of the radar page during aircraft display. Without an aircraft inside the display radius and with idle weather disabled, radar is shown only when this option is enabled. Off leaves only the activity pixel; Matrix rain still takes priority and quiet hours stay dark.")) + "</p>";
#endif
  html += F("<label>Radar-Umlauf<select name='radarSweepStyle'><option value='dot'");
  html += selected(!radarSweepLine.load(std::memory_order_relaxed));
  html += F(">Punkt</option><option value='line'");
  html += selected(radarSweepLine.load(std::memory_order_relaxed));
  html += F(">Strich</option></select></label><label>Radar-Umlaufintervall<select name='radarSweepInterval'><option value='0'");
  html += selected(radarSweepIntervalSeconds == 0);
  html += F(">Aus</option>");
  for (uint8_t seconds = 1; seconds <= 10; ++seconds) {
    html += "<option value='" + String(seconds) + "'" +
            selected(radarSweepIntervalSeconds == seconds) + ">" +
            String(seconds) + " s</option>";
  }
  html += F("</select></label><label>Dauer eines Umlaufs (Sekunden)<input type='number' name='radarSweepDuration' min='0.8' max='4' step='0.1' value='");
  const uint16_t sweepDuration = radarSweepDurationMs.load(std::memory_order_relaxed);
  html += String(sweepDuration / 1000) + "." + String((sweepDuration % 1000) / 100);
  html += F("'></label><p class='muted'>0 beim Intervall schaltet den Umlauf aus. Ist die Dauer länger als das Intervall, läuft der Umlauf ohne Pause.</p>");
  if (!radarTrailStorage)
    html += "<p class='pill warn'>" + String(uiText(
        "Radarspuren nicht verfügbar: externer Speicher konnte nicht reserviert werden.",
        "Radar trails unavailable: external memory could not be reserved.")) + "</p>";
  html += F("</fieldset>");
#if FLIGHTWALL_HAS_MATRIX
  html += F("<fieldset><legend>Startanzeige</legend><label class='check'><input type='checkbox' name='bootShowIp' value='1'");
  html += checked(bootShowIp.load(std::memory_order_relaxed));
  html += F("> IP-Adresse beim Start anzeigen</label></fieldset>");
  html += "<fieldset><legend>" + String(uiText("Matrixausrichtung", "Matrix orientation")) + "</legend><label>" + uiText("Ausrichtung", "Orientation") + "<select name='matrixOrientation'>";
  const uint8_t orientationMode = matrixOrientationMode.load(std::memory_order_relaxed);
  for (uint8_t mode : {uint8_t(AutoMatrixOrientation::Auto), uint8_t(AutoMatrixOrientation::Normal), uint8_t(AutoMatrixOrientation::Rotated)}) {
    html += String("<option value='") + AutoMatrixOrientation::name(mode) + "'" + selected(orientationMode == mode) + ">";
    html += mode == AutoMatrixOrientation::Auto ? uiText("Automatisch", "Automatic") : mode == AutoMatrixOrientation::Normal ? uiText("Normal", "Normal") : "180°";
    html += "</option>";
  }
  html += "</select></label><label class='check'><input type='checkbox' name='matrixAutoInvert' value='1'";
  html += checked(matrixAutoInvert.load(std::memory_order_relaxed));
  html += "> " + String(uiText("Automatik invertieren", "Invert automatic orientation")) + "</label><p class='muted'>" +
      uiText("Automatisch nutzt den LIS3DH-Lagesensor der Controllerplatine. Invertieren gleicht eine umgekehrte Montage aus und wirkt nur bei Automatik. Umschaltung nach etwa 2 Sekunden stabiler Lage; bei Bewegung, flacher Lage oder fehlendem Sensor bleibt die letzte gültige Ausrichtung erhalten. Beim ersten Start ohne gültige Lage gilt die bisherige manuelle Ausrichtung. Webanzeige und ausgeschlossener Defektrand bleiben unverändert.",
      "Automatic uses the controller's LIS3DH accelerometer. Inversion compensates for inverted board mounting and applies only in Automatic. Switches after about 2 seconds of stable orientation; motion, flat placement or a missing sensor retain the last valid rotation. Before the first valid reading the previous manual rotation is used. Web display and excluded physical columns are unchanged.") + "</p></fieldset>";
  html += F("<fieldset><legend>Matrixbreite</legend><label class='check'><input type='checkbox' name='matrixReducedWidth' value='1'");
  html += checked(matrixReducedWidth.load(std::memory_order_relaxed));
  html += F("> Defekte rechte Spalten ausblenden (125 Pixel)</label><p class='muted'>Die drei rechten Spalten bleiben schwarz. Die Matrixinhalte verwenden 125 statt 128 Pixel; die Webanzeige bleibt unverändert.</p></fieldset>");
  html += F("<fieldset><legend>Anzeigeseiten</legend><div class='fieldGrid'><label class='check'><input type='checkbox' name='smooth' value='1'");
  html += checked(smoothTransitions);
  html += F("> Sanfte Übergänge</label><label class='fieldWide'>Freitext (maximal 128 Zeichen)<textarea name='customText' maxlength='128' rows='3'>");
  html += htmlEscape(customPageText);
  html += F("</textarea></label><label>Freitext-Scrollgeschwindigkeit<select name='customScrollSpeed'><option value='2'");
  html += selected(customScrollSpeed == 2);
  html += F(">schnell</option><option value='1'");
  html += selected(customScrollSpeed == 1);
  html += F(">mittel</option><option value='0'");
  html += selected(customScrollSpeed == 0);
  html += F(">langsam</option></select></label></div><p class='muted'>Ein leerer Freitext überspringt die Seite automatisch.</p><div class='pageSettings'>");
  for (uint8_t page = 0; page < PAGE_COUNT; ++page) {
    html += "<label><input type='checkbox' name='page" + String(page) + "On' value='1'";
    html += checked(pageEnabled[page]);
    html += "> " + pageName(page) + "</label><label>Dauer (Sekunden)<input type='number' name='page";
    html += String(page) + "Sec' min='2' max='60' value='" + String(pageDurationMs[page] / 1000) + "'></label>";
  }
  html += F("</div><p class='muted'>Reihenfolge:</p><div class='orderGrid'>");
  for (uint8_t slot = 0; slot < PAGE_COUNT; ++slot) {
    html += "<label>Position " + String(slot + 1) + "<select name='order" + String(slot) + "'>";
    for (uint8_t page = 0; page < PAGE_COUNT; ++page) {
      html += "<option value='" + String(page) + "'" +
              selected(pageOrder[slot] == page) + ">" + pageName(page) + "</option>";
    }
    html += "</select></label>";
  }
  html += F("</div></fieldset><fieldset><legend>Helligkeit</legend><div class='fieldGrid'>");
  html += "<label class='fieldWide check'><input type='checkbox' name='brightnessButtonsEnabled' value='1'";
  html += checked(brightnessButtonsEnabled.load(std::memory_order_relaxed));
  html += "> " + String(uiText("Helligkeit über Taster ändern", "Change brightness using buttons")) + "</label>";
  html += "<p class='fieldWide muted'>" + String(uiText("Aus: UP/DOWN und beide Taster gleichzeitig werden ignoriert. Webeinstellung und Automatik bleiben wirksam.", "Off: UP/DOWN and both buttons together are ignored. Web settings and automatic brightness remain available.")) + "</p>";
  html += F("<label class='quarter check'><input type='checkbox' name='autoLight' value='1'");
  html += checked(automaticBrightnessEnabled);
  html += F("> BH1750-Automatik</label><label class='quarter'>Manuelle Stufe<select name='brightness'>");
  for (uint8_t i = 0; i < BRIGHTNESS_LEVEL_COUNT; ++i) {
    html += "<option value='" + String(i) + "'";
    if (i == manualBrightnessIndex) html += " selected";
    html += ">" + String(BRIGHTNESS_LEVELS[i]) + "%</option>";
  }
  html += F("</select></label><label class='quarter'>Schwelle dunkel (Lux)<input type='number' name='lowLux' min='1' max='500' step='1' value='");
  html += numberInputValue(lowLuxThreshold, 0);
  html += F("'></label><label class='quarter'>Schwelle hell (Lux)<input type='number' name='highLux' min='50' max='50000' step='10' value='");
  html += numberInputValue(highLuxThreshold, 0);
  html += F("'></label></div></fieldset>");
#endif
    html += "<fieldset><legend>Lookup</legend><a href='/lookups'>" + String(uiText("Lookup-Ergänzungen verwalten", "Manage lookup extensions")) + "</a></fieldset>";
    html += F("<fieldset><legend>Konfiguration sichern</legend><p class='muted'>Die Sicherungsdatei enthält auch WLAN-, MQTT- und OTA-Passwörter. Bewahre sie geschützt auf.</p><div class='buttonRow'><a class='button' href='/configuration.json' download>Konfiguration herunterladen</a><input id='configRestoreFile' type='file' accept='application/json,.json'><button type='button' onclick='restoreConfiguration()'>Sicherung wiederherstellen</button></div><p id='configRestoreResult' class='muted'></p></fieldset><button type='submit'>Einstellungen speichern</button></form><script>async function restoreConfiguration(){const f=document.getElementById('configRestoreFile').files[0],o=document.getElementById('configRestoreResult');if(!f){o.textContent='Bitte zuerst eine JSON-Datei auswählen.';return}if(!await(window.flightwallConfirm?window.flightwallConfirm('Gesamte Konfiguration ersetzen und Controller neu starten?'):Promise.resolve(confirm('Gesamte Konfiguration ersetzen und Controller neu starten?'))))return;o.textContent='Wiederherstellung läuft…';try{const r=await fetch('/configuration/restore',{method:'POST',headers:{'Content-Type':'application/json'},body:await f.text()});o.textContent=await r.text();if(r.ok)setTimeout(()=>location.href='/status',5000)}catch(e){o.textContent='Wiederherstellung fehlgeschlagen.'}}</script>");
  } else {
    html += F("<fieldset><legend>Status <small class='muted' id='statusRefresh'>wird automatisch aktualisiert</small></legend><div id='statusData'><div class='healthbar'>");
  html += statusError.length() ? F("<span class='pill warn'>● System eingeschränkt</span>") : F("<span class='pill ok'>● System OK</span>");
  html += lastAdsbError.length() ? F("<span class='pill bad'>● ADS-B Fehler</span>") : F("<span class='pill ok'>● ADS-B OK</span>");
  if (statusFlight.emergency)
    html += F("<span class='pill bad'>● TRANSPONDER-NOTFALL</span>");
  html += !(mqttWeatherEnabled||windWarningEnabled.load(std::memory_order_relaxed)) ? F("<span class='pill off'>● MQTT aus</span>") :
          (mqttConnected ? F("<span class='pill ok'>● MQTT OK</span>") : F("<span class='pill warn'>● MQTT getrennt</span>"));
#if FLIGHTWALL_HAS_MATRIX
  html += environmentSensorAvailable && lightSensorAvailable
              ? F("<span class='pill ok'>● Sensoren OK</span>")
              : F("<span class='pill warn'>● Sensor prüfen</span>");
#else
  html += environmentSensorAvailable
              ? F("<span class='pill ok'>● BME280 OK</span>")
              : F("<span class='pill off'>● BME280 nicht verbunden</span>");
#endif
  html += "<span class='pill " + String(moldRiskCssClass()) +
          "'>● Schimmelrisiko: " + moldRiskText() + "</span>";
  html += F("</div><div class='statusCards'><section class='statusCard'><h3>Netzwerk</h3><div class='status'><span>Verbindungsstatus</span><b>");
  html += WiFi.status() == WL_CONNECTED
              ? uiText("verbunden", "connected")
              : uiText("getrennt", "disconnected");
  html += F("</b><span>Hostname</span><b>http://");
  html += DEVICE_HOSTNAME;
  html += F(".local</b><span>IP-Adresse</span><b>");
  html += currentNetworkIpText();
  html += F("</b><span>Verbundenes WLAN</span><b>");
  html += WiFi.status() == WL_CONNECTED ? htmlEscape(WiFi.SSID()) : "-";
  html += F("</b><span>Gespeichertes WLAN</span><b>");
  html += htmlEscape(wifiSsid);
  html += F("</b><span>Signal</span><b>");
  html += wifiSignalQualityText();
  html += F("</b><span>Gateway / Router</span><b>");
  html += WiFi.status() == WL_CONNECTED ? WiFi.gatewayIP().toString() : "-";
  html += F("</b><span>Subnetzmaske</span><b>");
  html += WiFi.status() == WL_CONNECTED ? WiFi.subnetMask().toString() : "-";
  html += F("</b><span>DNS-Server</span><b>");
  html += WiFi.status() == WL_CONNECTED ? WiFi.dnsIP(0).toString() : "-";
  html += F("</b><span>WLAN-Kanal</span><b>");
  html += WiFi.status() == WL_CONNECTED ? String(WiFi.channel()) : "-";
  html += F("</b><span>MAC-Adresse</span><b>");
  html += WiFi.macAddress();
  html += "</b><span>" + String(uiText("WLAN-Funkmodus", "Wi-Fi radio mode")) + "</span><b>" + wifiModeName();
  html += "</b><span>Access Point</span><b>" + String(wifiAccessPointEnabled() ? uiText("aktiv", "active") : uiText("inaktiv", "inactive"));
  html += "</b><span>AP-SSID</span><b>" + (wifiAccessPointEnabled() ? htmlEscape(WiFi.softAPSSID()) : String("-"));
  html += "</b><span>AP-MAC</span><b>" + WiFi.softAPmacAddress();
  html += "</b><span>AP-IP</span><b>" + (wifiAccessPointEnabled() ? WiFi.softAPIP().toString() : String("-"));
  html += "</b><span>" + String(uiText("Letzte WLAN-Suche", "Last Wi-Fi scan")) + "</span><b>";
  html += wifiSurvey.stateName();
  html += " / ";
  html += wifiSurvey.phase;
  html += " / ";
  html += esp_err_to_name(wifiSurvey.error);
  html += " (";
  html += String(wifiSurvey.error);
  html += ") / event ";
  html += wifiSurvey.eventStatus.load() == UINT32_MAX ? String("-") : String(wifiSurvey.eventStatus.load());
  html += " / ";
  html += String(wifiSurvey.attempts);
  html += " / ";
  html += String(wifiSurvey.busy() ? millis() - wifiSurvey.started : wifiSurvey.duration);
  html += " ms";
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  html += "</b><span>" + String(uiText("Matrix-Anordnung", "Matrix layout")) + "</span><b>";
  html += largeFullPagesEnabled() ? uiText("Vollbild / Radar im Wechsel", "Full pages / alternating radar") : uiText("Geteilt", "Split");
#endif
  html += F("</b><span>Einrichtungsnetz</span><b>");
  html += wifiSetupAccessPointActive
              ? htmlEscape(wifiSetupAccessPointSsid + " / 192.168.4.1")
              : uiText("inaktiv", "inactive");
  html += F("</b><span>WLAN-Neuverbindungen</span><b>");
  html += String(wifiReconnectCount);
  html += F("</b><span>Webserver-Starts</span><b>");
  html += String(webServerStartCount);
  html += F("</b><span>Letzte WLAN-Unterbrechung</span><b>");
  html += lastWifiDisconnect ? ageText(lastWifiDisconnect) : "keine";
  html += F("</b><span>BH1750</span><b>");
  html += lightSensorAvailable ? "verbunden" : "nicht gefunden";
  html += F("</b><span>Lux</span><b>");
  html += isnan(filteredLux) ? "-" : String(filteredLux, 1);
  html += F("</b></div></section><section class='statusCard'><h3>Aktuelles Flugzeug</h3><div class='status'><span>Flug</span><b>");
  html += statusFlight.available ? displayAscii(statusFlight.flight) : "keiner";
  html += F("</b><span>Transponder</span><b>");
  html += statusFlight.squawk.length()
              ? htmlEscape(statusFlight.squawk + " " +
                  (statusFlight.emergency ? emergencyMeaning(statusFlight.squawk) : ""))
              : "-";
  html += F("</b><span>Notfallauswahl</span><b>");
  html += statusFlight.emergency
              ? String(statusFlight.emergencyIndex) + " / " +
                    String(statusFlight.emergencyCount)
              : "keine";
  html += F("</b><span>Airline / Typ</span><b>");
  html += statusFlight.available
              ? htmlEscape(displayAscii(statusFlight.airline) + " / " +
                           displayAscii(statusFlight.type))
              : "-";
  html += F("</b><span>Route</span><b>");
  html += statusFlight.available &&
                  (statusFlight.origin.length() || statusFlight.destination.length())
              ? htmlEscape(statusFlight.routeCodes.length()
                               ? statusFlight.routeCodes
                               : statusFlight.origin + " → " + statusFlight.destination)
              : "-";
  html += F("</b><span>Entfernung / Höhe</span><b>");
  html += statusFlight.available
              ? numberOrDash(statusFlight.distanceKm) + " km / " +
                    numberOrDash(statusFlight.altitudeFt, 0) + " ft"
              : "-";
  html += F("</b><span>Boden-/Flugstatus</span><b>");
  if (!statusFlight.available) {
    html += "-";
  } else if (statusFlight.verticalMotion == "rollt") {
    html += uiText("rollt", "taxiing");
  } else if (statusFlight.verticalMotion == "steht") {
    html += uiText("steht", "standing");
  } else if (statusFlight.verticalMotion == "am Boden") {
    html += uiText("am Boden", "on ground");
  } else if (statusFlight.verticalMotion == "steigt") {
    html += uiText("steigt", "climbing");
  } else if (statusFlight.verticalMotion == "sinkt") {
    html += uiText("sinkt", "descending");
  } else if (statusFlight.verticalMotion == "haelt") {
    html += uiText("hält Höhe", "level");
  } else {
    html += uiText("unbekannt", "unknown");
  }
  html += F("</b><span>CPA</span><b>");
  if (statusFlight.available) {
    html += numberOrDash(statusFlight.cpaKm) + " km / ";
    const String countdown = cpaCountdownText(statusFlight);
    html += countdown.length()
                ? uiText("noch ", "in ") + countdown
                : numberOrDash(statusFlight.cpaMinutes, 0) + " min";
  } else {
    html += "-";
  }
  html += F("</b><span>Special Type</span><b>");
  html += statusFlight.specialType.length()
              ? htmlEscape(statusFlight.specialType) : "nein";
  html += F("</b><span>Auswahlbegründung</span><b>");
  html += statusFlight.selectionReason.length()
              ? htmlEscape(statusFlight.selectionReason) : "-";
  html += F("</b><span>Radius normal / aktuell</span><b>");
  html += statusFlight.emergency
              ? numberInputValue(displayRadiusKm, 1) + " km / unbegrenzt"
              : numberInputValue(displayRadiusKm, 1) + " / " +
                    String(statusFlight.specialType.length()
                               ? displayRadiusKm * 2.0f : displayRadiusKm, 1) + " km";
  html += "</b></div></section><section class='statusCard wide'><h3>";
  html += uiText("Tagesstatistik Flugzeuge", "Daily aircraft statistics");
  html += "</h3><div class='status'><span>";
  html += uiText("Flugzeuge gesamt", "Unique aircraft");
  html += "</span><b>" + String(seenAircraftCount);
  html += "</b><span>";
  html += uiText("Specials gesamt", "Total specials");
  html += "</span><b>" + String(seenSpecialAircraftCount);
  html += "</b><span>";
  html += uiText("Special-Anteil", "Special share");
  html += "</span><b>";
  html += seenAircraftCount
              ? String(100.0f * seenSpecialAircraftCount /
                           static_cast<float>(seenAircraftCount), 1) + " %"
              : "-";
  html += "</b><span>";
  html += uiText("Erfassung seit", "Tracking since");
  html += "</span><b>" + dailyStatisticsStartedText();
  html += F("</b><span>7500 · Hijack</span><b>");
  html += String(specialAircraftCount(SpecialStatisticCategory::Emergency7500));
  html += F("</b><span>7600 · Radio</span><b>");
  html += String(specialAircraftCount(SpecialStatisticCategory::Emergency7600));
  html += F("</b><span>7700 · Emergency</span><b>");
  html += String(specialAircraftCount(SpecialStatisticCategory::Emergency7700));
  html += F("</b><span>German Airforce</span><b>");
  html += String(specialAircraftCount(SpecialStatisticCategory::GermanAirforce));
  html += F("</b><span>Military</span><b>");
  html += String(specialAircraftCount(SpecialStatisticCategory::Military));
  html += "</b><span>";
  html += uiText("Bundespolizei", "Federal Police");
  html += "</span><b>" +
          String(specialAircraftCount(SpecialStatisticCategory::FederalPolice));
  html += "</b><span>";
  html += uiText("Polizei", "Police");
  html += "</span><b>" +
          String(specialAircraftCount(SpecialStatisticCategory::Police));
  html += "</b><span>";
  html += uiText("Regierung", "Government");
  html += "</span><b>" +
          String(specialAircraftCount(SpecialStatisticCategory::Government));
  html += "</b><span>";
  html += uiText("Hubschrauber", "Helicopter");
  html += "</span><b>" +
          String(specialAircraftCount(SpecialStatisticCategory::Helicopter));
  html += "</b><span>";
  html += uiText("Luftschiff", "Airship");
  html += "</span><b>" +
          String(specialAircraftCount(SpecialStatisticCategory::Airship));
  html += F("</b><span>A380</span><b>");
  html += String(specialAircraftCount(SpecialStatisticCategory::A380));
  html += "</b><span>";
  html += uiText("Sonstige", "Other");
  html += "</span><b>" +
          String(specialAircraftCount(SpecialStatisticCategory::Other));
  html += "</b><span>";
  html += uiText("Special-Erfassung", "Special tracking");
  html += "</span><b>";
  html += specialAircraftTrackingLimitReached
              ? uiText("Limit erreicht", "limit reached")
              : String(seenSpecialAircraftCount) + " / " +
                    String(SPECIAL_AIRCRAFT_TRACKING_LIMIT);
  html += "</b><span>";
  html += uiText("Flugzeug-Erfassung", "Aircraft tracking");
  html += "</span><b>";
  html += aircraftTrackingLimitReached
              ? uiText("Limit erreicht", "limit reached")
              : String(seenAircraftCount) + " / " +
                    String(OBSERVED_AIRCRAFT_TRACKING_LIMIT);
  html += F("</b></div></section>");
  html += F("<section class='statusCard wide'><h3>");
  html += uiText("Special-Chronik", "Special chronicle");
  html += " · " + String(specialChronicleCount) + " / " +
          String(SPECIAL_CHRONICLE_LIMIT) + "</h3>";
  if (!specialChronicleCount) {
    html += "<p class='muted'>" +
            String(uiText("Heute wurde noch kein Special erkannt.",
                          "No special aircraft has been detected today.")) +
            "</p>";
  } else {
    html += "<div class='tableScroll'><table class='cacheTable'><thead><tr><th>" +
            String(uiText("Zuletzt gesehen", "Last seen")) +
            "</th><th>Flug</th><th>Klasse</th><th>Typ</th><th>min. Entfernung</th><th>min. CPA</th><th>Angezeigt</th><th>Auswahlbegründung</th></tr></thead><tbody>";
    size_t chronologicalOrder[SPECIAL_CHRONICLE_LIMIT];
    for (size_t index = 0; index < specialChronicleCount; ++index)
      chronologicalOrder[index] = index;
    for (size_t index = 1; index < specialChronicleCount; ++index) {
      const size_t candidate = chronologicalOrder[index];
      size_t position = index;
      while (position > 0 &&
             specialChronicle[chronologicalOrder[position - 1]].lastSeen <
                 specialChronicle[candidate].lastSeen) {
        chronologicalOrder[position] = chronologicalOrder[position - 1];
        --position;
      }
      chronologicalOrder[position] = candidate;
    }
    for (size_t offset = 0; offset < specialChronicleCount; ++offset) {
      const SpecialChronicleEntry &entry =
          specialChronicle[chronologicalOrder[offset]];
      html += "<tr><td>" + journalTimeText(entry.lastSeen) + "</td><td><b>" +
              journalFlightHtml(entry.flight, entry.hex) +
              "</b></td><td>" + htmlEscape(entry.specialType) +
              "</td><td>" + htmlEscape(entry.type) + "</td><td>" +
              numberOrDash(entry.minimumDistanceKm) + " km</td><td>" +
              numberOrDash(entry.minimumCpaKm) + " km</td><td>" +
              uiText(entry.displayed ? "ja" : "nein",
                     entry.displayed ? "yes" : "no") +
              "</td><td>" +
              htmlEscape(entry.selectionReason.length()
                             ? entry.selectionReason
                             : uiText("nicht ausgewählt", "not selected")) +
              "</td></tr>";
    }
    html += F("</tbody></table></div>");
  }
  if (specialChronicleLimitReached)
    html += "<p class='pill warn'>" +
            String(uiText("Chronik-Limit erreicht", "Chronicle limit reached")) +
            "</p>";
  html += F("<div class='buttonRow'><form class='inlineForm' method='get' action='/specials.json'><button type='submit'>JSON herunterladen</button></form><form class='inlineForm' method='get' action='/specials.csv'><button type='submit'>CSV herunterladen</button></form></div></section>");
  appendDailyJournalStatus(html);
  html += F("<section class='statusCard'><h3>ADS-B und Route</h3><div class='status'><span>ADS-B</span><b>");
  html += statusError.length() ? displayAscii(statusError) : "OK";
  html += F("</b><span>ADS-B-Fehler</span><b>");
  html += lastAdsbError.length() ? htmlEscape(lastAdsbError) : "keiner";
  html += F("</b><span>Routenfehler</span><b>");
  html += lastRouteError.length() ? htmlEscape(lastRouteError) : "keiner";
  html += F("</b><span>Routenstatus</span><b>");
  html += htmlEscape(currentRoute.status);
  html += F("</b><span>Routenquelle</span><b>");
  html += currentRoute.source.length() ? htmlEscape(currentRoute.source) : "-";
  html += F("</b><span>Routenqualität</span><b>");
  html += currentRoute.found()
              ? String(currentRoute.confidence) + "% · " +
                    htmlEscape(currentRoute.confidenceReason)
              : "-";
  html += F("</b><span>ADSBDB-Fallback</span><b>");
  html += adsbDbFallbackEnabled ? "aktiv" : "aus";
  html += F("</b><span>Routencache wartet auf Flash</span><b>");
  html += routeClient.hasPendingWrites() ? "ja" : "nein";
  html += F("</b><span>Aktive ADS-B-Quelle</span><b>");
  html += activeAdsbSourceName();
  html += F("</b><span>Bevorzugte ADS-B-Quelle</span><b>");
  html += adsbSourceName(activeAdsbSource);
  html += F("</b><span>Automatisches Failover</span><b>");
  html += automaticAdsbFailover
              ? (currentAdsbSource == activeAdsbSource
                     ? uiText("bereit", "ready")
                     : String(uiText("aktiv seit ", "active for ")) +
                           ageText(adsbFailoverSince))
              : uiText("aus", "off");
  html += F("</b><span>Empfangen / Kandidaten</span><b>");
  html += String(lastReceivedAircraft) + " / " + String(lastCandidateAircraft);
  html += F("</b><span>Letzter Erfolg</span><b>");
  html += ageText(lastAdsbSuccess);
  html += F("</b></div></section>");
  appendAdsbSourceDiagnosticsHtml(html);
  appendRouteDiagnosticsHtml(html);
  appendLookupStatusHtml(html);
  html += F("<section class='statusCard'><h3>Konfiguration</h3><div class='status'><span>Standort / Blickrichtung</span><b>");
  html += numberInputValue(siteLatitude, 6) + " / " + numberInputValue(siteLongitude, 6) +
          " / " + numberInputValue(viewHeading, 0) + "°";
  html += F("</b>");
  if (siteName.length())
    html += F("<span class='statusNote muted' style='font-size:.85rem;font-weight:400'>%FW_SITE_NAME%</span>");
  html += F("<span>Anzeigeradius</span><b>");
  html += numberInputValue(displayRadiusKm, 1) + " km";
  html += F("</b><span>Höhenfilter</span><b>");
  html += altitudeFilterEnabled ? "bis " + String(maximumAltitudeFt) + " ft" : "aus";
  html += F("</b><span>Kleinflugzeugfilter</span><b>");
  html += hideSportAircraft ? "aktiv" : "aus";
#if FLIGHTWALL_HAS_MATRIX
  html += F("</b><span>Wetteranzeige</span><b>");
  html += environmentIdleDisplayEnabled ? "aktiv" : "aus";
#endif
  html += F("</b></div></section><section class='statusCard wide'><h3>Übersetzungstabellen</h3><div class='status'><span>Unbekannte Flughäfen</span><b>");
  html += unknownCodesText(true);
  html += F("</b><span>Unbekannte Airlines</span><b>");
  html += unknownCodesText(false);
  html += "</b><span>";
  html += uiText("Überlauf Flughäfen / Airlines",
                 "Overflow airports / airlines");
  html += "</span><b>" + String(droppedUnknownAirports()) + " / " +
          String(droppedUnknownAirlines());
  html += F("</b></div><form class='inlineForm' method='get' action='/unknown-codes.json'><button type='submit'>");
  html += uiText("Codes herunterladen (.json)", "Download codes (.json)");
  html += F("</button></form></section><details id='technicalDiagnosis' class='statusCard wide'><summary>Technische Diagnose</summary><div class='status'><span>ADS-B-Quelle 1</span><b>");
  html += htmlEscape(adsbUrl1);
  html += F("</b><span>ADS-B-Quelle 2</span><b>");
  html += adsbUrl2.length() ? htmlEscape(adsbUrl2) : "nicht konfiguriert";
  html += F("</b><span>ADS-B-Quelle 3</span><b>");
  html += htmlEscape(adsbFiUrl());
  html += F("</b><span>Letzter Versuch</span><b>");
  html += ageText(lastAdsbAttempt);
  html += F("</b><span>Anzeige aktualisiert</span><b>");
  html += ageText(statusUpdated);
  html += F("</b><span>ADS-B-Zeitstempel</span><b>");
  html += lastFeedTimestamp ? String(lastFeedTimestamp) : "-";
  html += F("</b><span>Firmware</span><b>");
  html += APP_VERSION;
  html += F("</b><span>OTA</span><b>");
  html += otaPassword.length() >= 8 ? "konfiguriert" : "nicht konfiguriert";
  html += F("</b><span>Erstellt</span><b>");
  html += BUILD_TIMESTAMP;
  html += F("</b><span>Laufzeit</span><b>");
  html += uptimeText();
  html += F("</b><span>Freier RAM</span><b>");
  html += String(statusMemory.freeInternal / 1024) + " KiB (Minimum " +
          String(statusMemory.minimumInternal / 1024) + " KiB)";
  html += "</b><span>" + String(uiText("Größter freier interner Block", "Largest free internal block")) +
          "</span><b>" + String(statusMemory.largestInternal) + " Bytes";
  html += "</b><span>" + String(uiText("Radarspuren-Speicher", "Radar trail storage")) + "</span><b>";
  html += radarTrailStorage
      ? "PSRAM · " + String(sizeof(RadarTrailStorage)) + " Bytes"
      : String(uiText("Nicht verfügbar; Live-Radar bleibt aktiv", "Unavailable; live radar remains active"));
  const auto &textMemory = psramTextMemoryStats();
  html += "</b><span>" + String(uiText("Statistik-/Journaltabellen", "Statistics/journal tables")) + "</span><b>";
  html += statisticsTablesReady() ? "PSRAM" : uiText("nicht verfügbar - Erfassung deaktiviert", "unavailable - collection disabled");
  html += " · " + String(statisticsTableBytes()) + " Bytes / " + String(statisticsTableFailures()) +
      uiText(" Reservierungsfehler", " allocation failures");
  html += "</b><span>" + String(uiText("Journal-/Cachetexte", "Journal/cache text")) + "</span><b>PSRAM · " +
          String(textMemory.allocatedBytes) + " Bytes / " + String(textMemory.blocks) +
          " " + uiText("Textpuffer", "text buffers");
  html += "</b><span>" + String(uiText("Textspeicher-Fehler", "Text allocation failures")) + "</span><b>" +
          String(textMemory.allocationFailures);
  html += F("</b><span>ESP32-S3-Chiptemperatur</span><b>");
  html += numberOrDash(chipTemperatureC()) + " °C";
  html += F("</b></div></details><section class='statusCard'><h3>Wetter und Sensoren</h3><div class='status'><span>BME280</span><b>");
  if (environmentSensorAvailable) {
    html += "verbunden / 0x" + String(environmentSensorAddress, HEX) +
#if FLIGHTWALL_HAS_MATRIX
            (environmentSensorOnStemma ? " / STEMMA QT" : " / GPIO 3/9");
#else
            " / GPIO 16/17";
#endif
  } else {
    html += "nicht gefunden";
  }
  html += F("</b><span>Umgebungstemperatur</span><b>");
  html += numberOrDash(ambientTemperatureC) + " °C" + weatherTrendText(0);
  html += F("</b><span>Relative Feuchte</span><b>");
  html += numberOrDash(relativeHumidityPercent) + " %" + weatherTrendText(1);
  html += "</b><span>" + String(uiText("Quelle Temperatur / Feuchte / Druck", "Temperature / humidity / pressure source")) + "</span><b>";
  html += climateSourceText(0);html += " · ";
  html += climateSourceText(1);html += " · ";html += climateSourceText(2);
  html += F("</b><span>Schimmelrisiko</span><b class='");
  html += moldRiskCssClass();
  html += "'>" + String(moldRiskText());
  if(outdoorClimateInUse.load(std::memory_order_relaxed))html += uiText(" (MQTT-Außenwerte; keine Raum-Schimmelbewertung)"," (MQTT outdoor data; no indoor mold assessment)");
  html += F("</b><span>Taupunkt</span><b>");
  html += numberOrDash(dewPointC) + " °C";
  html += F("</b><span>Kritische Oberflächentemperatur</span><b>");
  html += outdoorClimateInUse.load(std::memory_order_relaxed) ? String("N/A") : numberOrDash(moldCriticalSurfaceTemperatureC) + " °C";
  html += F("</b><span>Dauer erhöhter Feuchte</span><b>");
  html += outdoorClimateInUse.load(std::memory_order_relaxed) ? String("N/A") : elevatedHumidityDurationText();
  html += F("</b><p class='statusNote muted'>Oberflächen unterhalb dieses Werts können 80 % relative Feuchte erreichen.</p><span>Luftdruck auf Meereshöhe</span><b>");
  html += numberOrDash(airPressureHpa) + " hPa" + weatherTrendText(2);
  html += F("</b><span>Stationsdruck (BME280 roh)</span><b>");
  html += numberOrDash(stationPressureHpa) + " hPa";
#if FLIGHTWALL_HAS_MATRIX
  html += F("</b><span>Wetterdaten-Ruheanzeige</span><b>");
  html += environmentIdleDisplayEnabled ? "aktiv" : "aus";
#endif
  html += F("</b><span>MQTT</span><b>");
  html += !(mqttWeatherEnabled||windWarningEnabled.load(std::memory_order_relaxed)) ? "aus" : (mqttConnected ? "verbunden" : "getrennt");
  html += F("</b><span>MQTT-Server</span><b>");
  html += htmlEscape(mqttHost) + ":" + String(mqttPort);
  html += F("</b><span>MQTT Client-ID</span><b>");
  html += htmlEscape(mqttRuntimeReport.clientId);
  html += F("</b><span>Letzte MQTT-Nachricht</span><b>");
  html += ageText(lastMqttMessage);
  html += F("</b><span>MQTT-Fehler</span><b>");
  html += mqttLastError.length() ? htmlEscape(mqttLastError) : "keiner";
  html += F("</b><span>MQTT DNS / TCP / CONNACK</span><b>");
  html += String(mqttRuntimeReport.dnsMs)+" / "+String(mqttRuntimeReport.tcpMs)+" / "+String(mqttRuntimeReport.connackMs)+" ms";
  for(unsigned i=0;i<MQTT_TOPIC_COUNT;++i){
    html += "</b><span>MQTT Topic ";html+=String(i+1);html+=uiText(" / SUBACK / OK / ungültig</span><b>"," / SUBACK / valid / invalid</span><b>");
    html+=String(mqttRuntimeReport.subscription[i]);html+=" / ";html+=String(mqttRuntimeReport.valid[i]);html+=" / ";html+=String(mqttRuntimeReport.invalid[i]);
  }
  html += F("</b><span>Wind / Richtung</span><b>");
  html += numberOrDash(statusWindSpeed) + " km/h / " +
          (statusWindDirection.length() ? htmlEscape(statusWindDirection) : "-");
  html += F("</b><span>Windböen</span><b>");
  html += numberOrDash(statusWindGust) + " km/h";
  html += F("</b><span>Regen heute</span><b>");
  html += numberOrDash(statusRain) + " mm";
  html += F("</b></div></section><section class='statusCard'><h3>");
#if FLIGHTWALL_HAS_MATRIX
  html += "Display</h3><div class='status'><span>" + String(uiText("Matrixdrehung", "Matrix rotation")) + "</span><b>";
  html += matrixEffectiveRotation180.load(std::memory_order_relaxed) ? "180°" : "0°";
  html += "</b><span>" + String(uiText("Ausrichtungswahl", "Orientation mode")) + "</span><b>" + AutoMatrixOrientation::name(matrixOrientationMode.load(std::memory_order_relaxed));
  html += matrixAutoInvert.load(std::memory_order_relaxed) ? uiText(" · Automatik invertiert", " · Automatic inverted") : "";
  html += "</b><span>LIS3DH</span><b>";
  html += orientationSensorAvailable.load(std::memory_order_relaxed) ? String("0x") + String(orientationSensorAddress.load(std::memory_order_relaxed), HEX) : String(uiText("nicht gefunden", "not found"));
  html += "</b><span>" + String(uiText("Lage stabil", "Orientation stable")) + "</span><b>" + (orientationStable.load(std::memory_order_relaxed) ? uiText("ja", "yes") : uiText("nein / letzte Lage bleibt", "no / retaining rotation"));
  html += "</b><span>LIS3DH X/Y/Z (g)</span><b>" + numberOrDash(orientationX.load()) + " / " + numberOrDash(orientationY.load()) + " / " + numberOrDash(orientationZ.load());
  html += "</b><span>" + String(uiText("Helligkeit über Taster", "Brightness buttons")) + "</span><b>";
  html += brightnessButtonsEnabled.load(std::memory_order_relaxed) ? uiText("aktiviert", "enabled") : uiText("deaktiviert", "disabled");
#if FLIGHTWALL_MATRIX_HEIGHT == 32
  html += "</b><span>" + String(uiText("Radar ohne angezeigtes Flugzeug", "Radar without displayed aircraft")) + "</span><b>";
  html += radarIdleEnabled.load(std::memory_order_relaxed) ? uiText("aktiviert", "enabled") : uiText("deaktiviert", "disabled");
#endif
  html += F("</b><span>Helligkeit</span><b>");
  if (quietMatrixDimming())
    html += String(BRIGHTNESS_LEVELS[0]) + "% / " + uiText("Nachtruhe", "Quiet hours");
  else
    html += String(BRIGHTNESS_LEVELS[brightnessIndex]) + "% / " +
            (automaticBrightnessEnabled ? "Automatik" : "manuell");
  html += F("</b><span>Matrix-Farbtiefe</span><b>");
  html += String(BIT_DEPTH) + " Bit";
  html += F("</b><span>Matrix-Refresh</span><b>");
  html += String(matrixRefreshHz) + " Hz";
#ifdef FLIGHTWALL_TIMING_DIAG
  html += "</b><span>Matrix-Timing</span><b><a href='/matrix-timing'>Timing-Diagnose</a>";
#endif
  html += F("</b><span>Bildübergabe</span><b>");
  html += String(matrixShowLastUs) + " / max. " +
          String(matrixShowMaxUs) + " µs";
#else
  html += F("Server</h3><div class='status'><span>Betriebsart</span><b>ESP32-S3 ohne Matrix");
#endif
  html += F("</b><span>Status-LED</span><b>");
  html += statusLedBrightnessMode == 0
      ? "aus"
      : String(statusLedStateName(statusLedState())) +
            (statusLedBrightnessMode == 1 ? " / schwach" : " / normal");
  html += F("</b><span>Blickgeometrie</span><b>");
  html += numberInputValue(observerElevationM, 0) + " m NHN / weit unter " +
          numberInputValue(farDirectionElevationDeg, 0) + "°";
  struct tm localClock;
  html += F("</b><span>Lokale Zeit</span><b>");
  if (readLocalClock(localClock)) {
    char clockText[20];
    strftime(clockText, sizeof(clockText), "%d.%m.%Y %H:%M", &localClock);
    html += clockText;
  } else {
    html += "warte auf NTP";
  }
  html += F("</b><span>Nachtmodus</span><b>");
  html += quietHoursEnabled ?
      (minutesAsTime(quietHoursStartMinutes) + "–" +
       minutesAsTime(quietHoursEndMinutes) +
       (quietHoursAreActive() ? " / aktiv" : " / inaktiv")) : "aus";
  html += F("</b></div></section><details id='taskDiagnosis' class='statusCard wide'><summary>Task- und Resetdiagnose</summary><div class='status'><span>Tasks</span><b>");
#if FLIGHTWALL_HAS_MATRIX
    html += F("Netz Core 0 / Web Core 0 / MQTT Core 0 / Display Core 1");
#else
    html += F("Netz Core 0 / Web Core 0 / MQTT Core 0 / Server Core 1");
#endif
  html += F("</b><span>Stackreserve</span><b>");
  html += networkTaskHandle ? String(uxTaskGetStackHighWaterMark(networkTaskHandle) * sizeof(StackType_t)) : "-";
  html += " / ";
  html += displayTaskHandle ? String(uxTaskGetStackHighWaterMark(displayTaskHandle) * sizeof(StackType_t)) : "-";
  html += F(" Bytes</b><span>Web-Stackreserve</span><b>");
  html += webTaskHandle ? String(uxTaskGetStackHighWaterMark(webTaskHandle) * sizeof(StackType_t)) : "-";
  html += F(" Bytes</b><span>MQTT-Stackreserve</span><b>");
  html += mqttTaskHandle ? String(uxTaskGetStackHighWaterMark(mqttTaskHandle) * sizeof(StackType_t)) : "-";
  html += F(" Bytes</b><span>Letzter Reset</span><b>");
  html += resetReasonText();
  html += F("</b><span>Gespeicherter Absturz</span><b>");
  if (CrashDiagnostics::available()) {
    html += htmlEscape(CrashDiagnostics::reason());
    const auto& crash = CrashDiagnostics::latest();
    if (crash.snapshotValid) { html += " · "; html += htmlEscape(crash.snapshot.firmware); }
    html += CrashDiagnostics::durable() ? " · NVS" : " · RTC (Speicherung fehlgeschlagen)";
  } else html += uiText("Noch kein Datensatz", "No record yet");
  html += F(" · <a href='/diagnostics/crash.json'>Absturzdiagnose herunterladen</a>");
  html += F("<br><small>Letzter gespeicherter Datensatz; bleibt bei normalen Neustarts erhalten. Speicher-/Phasenwerte sind die letzte Stichprobe vor dem Absturz.</small>");
  html += F("</b><span>Netzphase beim Watchdog-Reset</span><b>");
  html += networkPhaseName(previousResetNetworkPhase);
  html += F("</b><span>Maximale Netzlaufzeiten</span><b>");
  html += networkPhaseTimingText();
  html += F("</b></div></details></div></div><form method='post' action='/restart' onsubmit=\"return confirm('ESP wirklich neu starten?')\"><p><button type='submit'>ESP neu starten</button></p></form></fieldset>");
  if (includeRouteCache) {
    const std::vector<RouteCacheEntryInfo> cacheEntries =
        routeClient.cacheEntries(lastFeedTimestamp);
    html += F("<fieldset id='routeCache'><legend>Routencache</legend><p class='muted'>Gefundene Routen gelten sechs Stunden und werden zusätzlich anhand von Position, Höhe und Flugbewegung geprüft. ADSBDB-Routen bleiben nur im RAM. Negative Ergebnisse gelten eine Stunde und erkannte Einsatzrufzeichen 30 Minuten. Unplausible Routen werden verworfen und nicht gespeichert.</p>");
    if (routedFlight.length()) {
      html += F("<form class='inlineForm' method='post' action='/route-cache/refresh'><input type='hidden' name='callsign' value='");
      html += htmlEscape(routedFlight);
      html += F("'><button type='submit'>Aktuelle Route neu laden</button></form>");
    }
    html += F("<form class='inlineForm' method='post' action='/route-cache/clear' onsubmit=\"return confirm('Gesamten Routencache wirklich löschen?')\"><button class='danger' type='submit'>Gesamten Cache löschen</button></form>");
    if (cacheEntries.empty()) {
      html += F("<p>Der Routencache ist leer.</p>");
    } else {
      html += F("<div style='overflow-x:auto'><table class='cacheTable'><thead><tr><th>Callsign</th><th>Route</th><th>Quelle</th><th>Alter</th><th>Speicher</th><th>Aktionen</th></tr></thead><tbody>");
      for (const RouteCacheEntryInfo& entry : cacheEntries) {
        String age = "-";
        if (lastFeedTimestamp && entry.updated && lastFeedTimestamp >= entry.updated) {
          const uint32_t seconds = lastFeedTimestamp - entry.updated;
          if (seconds < 3600U) age = String(seconds / 60U) + " min";
          else if (seconds < 86400U) age = String(seconds / 3600U) + " h";
          else age = String(seconds / 86400U) + " d";
        }
        String storage;
        if (entry.inMemory) storage += "RAM";
        if (entry.persistent) {
          if (storage.length()) storage += " + ";
          storage += "Flash";
        }
        if (entry.pendingWrite) storage += " / wartet";
        if (entry.expired) storage += " / abgelaufen";
        html += F("<tr><td><b>");
        html += htmlEscape(entry.callsign);
        html += F("</b></td><td>");
        html += entry.found
                    ? htmlEscape(entry.routeCodes.length()
                                     ? entry.routeCodes : "gefunden")
                    : "nicht gefunden";
        html += F("</td><td>");
        html += entry.source.length() ? htmlEscape(entry.source) : "-";
        html += F("</td><td>");
        html += age;
        html += F("</td><td>");
        html += storage;
        html += F("</td><td class='cacheActions'>");
        if (entry.callsign == routedFlight) {
          html += F("<form class='inlineForm' method='post' action='/route-cache/refresh'><input type='hidden' name='callsign' value='");
          html += htmlEscape(entry.callsign);
          html += F("'><button class='smallButton' type='submit'>Neu laden</button></form>");
        }
        html += F("<form class='inlineForm' method='post' action='/route-cache/delete' onsubmit=\"return confirm('Diesen Cacheeintrag löschen?')\"><input type='hidden' name='callsign' value='");
        html += htmlEscape(entry.callsign);
        html += F("'><button class='smallButton danger' type='submit'>Löschen</button></form></td></tr>");
      }
      html += F("</tbody></table></div>");
    }
    html += F("</fieldset>");
  }
  }
  if (configurationPage) {
    html += F(R"HTML(<script>
const wifiScanButton=document.getElementById('wifiScanButton');
const wifiScanLabel=document.getElementById('wifiScanLabel');
const wifiScanResults=document.getElementById('wifiScanResults');
const wifiScanStatus=document.getElementById('wifiScanStatus');
const wifiSsid=document.getElementById('wifiSsid');
function wifiScanError(data){
  return [data.phase,data.error_name,data.error_code!==undefined?'code '+data.error_code:'',
    data.scan_done_status!=null?'event '+data.scan_done_status:''].filter(Boolean).join(' · ');
}
async function pollWifiScan(){
  try{
    const response=await fetch('/api/wifi-scan',{cache:'no-store'});
    const data=await response.json();
    if(data.state==='running'){
      wifiScanStatus.textContent='Suche läuft …';
      setTimeout(pollWifiScan,700);
      return;
    }
    if(!response.ok||data.state!=='ready')throw new Error(wifiScanError(data));
    wifiScanResults.replaceChildren();
    const placeholder=document.createElement('option');
    placeholder.value='';placeholder.textContent='WLAN auswählen …';placeholder.selected=true;
    wifiScanResults.appendChild(placeholder);
    data.networks.forEach(network=>{
      const option=document.createElement('option');
      option.value=network.ssid;
      option.dataset.open=network.open?'1':'0';
      option.textContent=network.ssid+' · '+network.rssi+' dBm · '+network.security+
          (network.current?' · aktuell':'');
      wifiScanResults.appendChild(option);
    });
    wifiScanLabel.hidden=false;
    wifiScanStatus.textContent=data.networks.length?
        data.networks.length+' WLANs gefunden':'Keine WLANs gefunden.';
    wifiScanButton.disabled=false;
  }catch(error){
    wifiScanStatus.textContent='WLAN-Suche fehlgeschlagen.'+(error.message?' '+error.message:'');
    wifiScanButton.disabled=false;
  }
}
wifiScanButton.addEventListener('click',async()=>{
  wifiScanButton.disabled=true;
  wifiScanStatus.textContent='Suche läuft …';
  try{
    const response=await fetch('/api/wifi-scan',{method:'POST'});
    const data=await response.json();
    if(!response.ok)throw new Error(data.message||wifiScanError(data)||('HTTP '+response.status));
    pollWifiScan();
  }catch(error){
    wifiScanStatus.textContent='WLAN-Suche fehlgeschlagen.'+(error.message?' '+error.message:'');
    wifiScanButton.disabled=false;
  }
});
wifiScanResults.addEventListener('change',()=>{
  const option=wifiScanResults.selectedOptions[0];
  if(!option||!option.value)return;
  wifiSsid.value=option.value;
  const openNetwork=document.querySelector("input[name='wifiOpen']");
  if(openNetwork)openNetwork.checked=option.dataset.open==='1';
});
</script>)HTML");
  } else {
    html += F("<script>let statusBusy=false;async function refreshStatus(){"
            "if(statusBusy||document.hidden)return;statusBusy=true;"
            "const note=document.getElementById('statusRefresh');"
            "const current=document.getElementById('statusData');"
            "const openDetails=current?[...current.querySelectorAll('details[id][open]')].map(item=>item.id):[];"
            "try{const response=await fetch('/api/status-fragment',{cache:'no-store'});if(!response.ok)throw 0;"
            "const fresh=await response.text();"
            "if(fresh&&current){current.innerHTML=fresh;openDetails.forEach(id=>{const item=document.getElementById(id);if(item)item.open=true;});}"
            "if(note)note.textContent='aktualisiert '+new Date().toLocaleTimeString('de-DE');"
            "}catch(error){if(note)note.textContent='Aktualisierung fehlgeschlagen';}"
            "finally{statusBusy=false;}}setInterval(refreshStatus,10000);</script>");
  }
#if FLIGHTWALL_HAS_MATRIX
  html += F("<p class='muted'>UP/DOWN: manuell; beide Tasten: Automatik.</p>");
#endif
  if (configurationPage) {
    html += zonsAirportTemplatesHtml();
    html += siteProfilesEditorScript();
    html += settingsProfilesEditorScript();
    html += configUiScript();
  }
  html += F("</body></html>");
  translateWebPageToEnglish(html);
  // Insert all user values in one pass; names resembling placeholders stay literal.
  const String callsign = htmlEscape(statusFlight.available && statusFlight.flight.length() && statusFlight.flight != statusFlight.hex
      ? statusFlight.flight : String("DLH123"));
  const String site = htmlEscape(siteName);
  if (configurationPage) {
    const PsramBuffer profiles = siteProfiles().encode();
    const PsramBuffer airports = nearbyAirportTemplates(siteLatitude, siteLongitude);
    const PsramBuffer profileAttribute = escapedProfileAttribute(profiles);
    const PsramBuffer airportAttribute = escapedProfileAttribute(airports);
    if (profiles.failed() || airports.failed() || profileAttribute.failed() || airportAttribute.failed() || !siteProfiles().profiles().size())
      html.reserve(PsramBuffer::maximumSize + 1);
    else fillSitePageValues(html, site.c_str(), callsign.c_str(), profileAttribute.c_str(), airportAttribute.c_str());
  } else fillSitePageValues(html, site.c_str(), callsign.c_str());
  return html;
}


void handleStatusFragment() {
  PsramBuffer page = webPage(false, false);
  if (page.failed()) {
    sendPsramResponse("text/html; charset=utf-8",page);
    return;
  }
  const String opening = "<div id='statusData'>";
  const String closing = "</div><form method='post' action='/restart'";
  const int start = page.indexOf(opening);
  const int end = start >= 0 ? page.indexOf(closing, start) : -1;
  if (start < 0 || end < 0) {
    webServer.send(500, "text/plain; charset=utf-8", "Status nicht verfügbar");
    return;
  }

  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader("Connection", "close");
  sendPsramResponse("text/html; charset=utf-8", page, start+opening.length(), end-start-opening.length());
}


bool validFlightWallHost(const String &host) {
  if (!host.length()) return false;
  for (size_t i = 0; i < host.length(); ++i) {
    const char c = host[i];
    if (!isalnum(static_cast<unsigned char>(c)) && c != '.' && c != '-' && c != '_') {
      return false;
    }
  }
  return true;
}


bool applyWebSettings() {
#if FLIGHTWALL_HAS_MATRIX
  const bool requestedFinder = webServer.hasArg("aircraftFinder");
  const bool oldQuietDim = quietMatrixDim.load(std::memory_order_relaxed);
  bool requestedQuietDim = oldQuietDim;
  if (webServer.hasArg("quietMatrixMode")) {
    const String mode = webServer.arg("quietMatrixMode");
    if (mode != "off" && mode != "dim") {
      webServer.send(400, "text/plain", "Invalid quiet hours display mode"); return false;
    }
    requestedQuietDim = mode == "dim";
  }
  const bool hasBoard = webServer.hasArg("airportBoardCode");
  uint32_t board = airportBoardSetting.load(std::memory_order_relaxed);
  if (hasBoard) {
    const String code = webServer.arg("airportBoardCode");
    board = AirportBoard::packCode(code.c_str(), code.length());
    if (!board) {
      webServer.send(400, "text/plain; charset=utf-8",
          uiText("Flughafencode: 3 oder 4 Buchstaben/Ziffern.", "Airport code: 3 or 4 letters/digits."));
      return false;
    }
    if (webServer.hasArg("airportBoard")) board |= AirportBoard::Enabled;
  }
#endif
#if FLIGHTWALL_HAS_MATRIX
  bool requestedSimplePages = matrixSimplePages.load(std::memory_order_relaxed);
  if (webServer.hasArg("matrixPageProfile") &&
      !SimpleMatrixPages::parse(webServer.arg("matrixPageProfile").c_str(), requestedSimplePages)) {
    webServer.send(400, "text/plain", "Invalid matrix page profile"); return false;
  }
  uint8_t requestedOrientation = webServer.hasArg("matrixRotation180") ? AutoMatrixOrientation::Rotated : AutoMatrixOrientation::Normal;
  if (webServer.hasArg("matrixOrientation") &&
      !AutoMatrixOrientation::parse(webServer.arg("matrixOrientation").c_str(), requestedOrientation)) {
    webServer.send(400, "text/plain", "Invalid Matrix orientation mode"); return false;
  }
#endif
  for(const char*field:{"mqttTemperatureTopic","mqttHumidityTopic","mqttPressureTopic","mqttDewPointTopic"})if(webServer.hasArg(field) && !validMqttClimateTopic(webServer.arg(field))){
    webServer.send(400,"text/plain; charset=utf-8","Invalid MQTT climate topic");return false;
  }
  const bool hasWindSettings=webServer.hasArg("windWarningThreshold")||webServer.hasArg("windWarning");
  const bool requestedWindWarning=hasWindSettings?webServer.hasArg("windWarning"):windWarningEnabled.load(std::memory_order_relaxed);
  uint16_t requestedWindThreshold=windWarningThreshold.load(std::memory_order_relaxed);
  if(webServer.hasArg("windWarningThreshold")){
    const String text=webServer.arg("windWarningThreshold");char *end=nullptr;
    const double value=strtod(text.c_str(),&end);
    if(end==text.c_str()||*end||text[0]==' '||text[0]=='\t'||!isfinite(value)||value<1||value>300||floor(value)!=value){webServer.send(400,"text/plain","Invalid wind warning threshold (1-300 km/h)");return false;}
    requestedWindThreshold=static_cast<uint16_t>(value);
  }
  if(requestedWindWarning && !validMqttClimateTopic(webServer.hasArg("windGustTopic")?webServer.arg("windGustTopic"):windGustTopic)){
    webServer.send(400,"text/plain","Invalid wind gust topic");return false;
  }
  if(requestedWindWarning && !(webServer.hasArg("windGustTopic")?webServer.arg("windGustTopic"):windGustTopic).length()){
    webServer.send(400,"text/plain","Wind gust topic is required");return false;
  }
  float requestedMqttElevation=mqttWeatherElevationM;
  if(webServer.hasArg("mqttWeatherElevation")){
    const String text=webServer.arg("mqttWeatherElevation");char*end=nullptr;
    requestedMqttElevation=strtof(text.c_str(),&end);
    if(end==text.c_str() || *end || !isfinite(requestedMqttElevation) || requestedMqttElevation< -500 || requestedMqttElevation>9000){
      webServer.send(400,"text/plain; charset=utf-8","Invalid MQTT station elevation");return false;
    }
  }

#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  uint8_t requestedLayout = matrixLargeLayout.load(std::memory_order_relaxed);
  if (webServer.hasArg("matrixLayout") &&
      !LargeMatrixLayout::parse(webServer.arg("matrixLayout").c_str(), requestedLayout)) {
    webServer.send(400, "text/plain; charset=utf-8", uiText("Ungültiges Matrixlayout.", "Invalid matrix layout."));
    return false;
  }
  uint8_t requestedRadarLabels = matrixRadarLabels.load(std::memory_order_relaxed);
  if (webServer.hasArg("matrixRadarLabels") &&
      !IdleRadarLabels::parseLayout(webServer.arg("matrixRadarLabels").c_str(), requestedRadarLabels)) {
    webServer.send(400, "text/plain; charset=utf-8", "Invalid radar label layout"); return false;
  }
  uint8_t requestedIdleRadar = matrixIdleRadar.load(std::memory_order_relaxed);
  if (webServer.hasArg("matrixIdleRadar") &&
      !RadarIdle::parse(webServer.arg("matrixIdleRadar").c_str(), requestedIdleRadar)) {
    webServer.send(400, "text/plain; charset=utf-8", uiText("Ungültiger Leerlauf-Radarmodus.", "Invalid idle radar mode."));
    return false;
  }
#endif
  // Do not report a successful save while silently retaining an old address.
  for (const char *field : {"adsbUrl1", "adsbUrl2", "routeUrl"}) {
    if (!webServer.hasArg(field)) continue;
    String address = webServer.arg(field); address.trim();
    if (address.length() && !address.startsWith("http://") && !address.startsWith("https://")) {
      webServer.send(400, "text/plain; charset=utf-8", uiText(
          "ADS-B- und Routen-Adressen müssen mit http:// oder https:// beginnen.",
          "ADS-B and route URLs must start with http:// or https://."));
      return false;
    }
  }
  if (webServer.hasArg("mqttHost")) {
    String host = webServer.arg("mqttHost"); host.trim();
    if (host.length() && !validFlightWallHost(host)) {
      webServer.send(400, "text/plain; charset=utf-8", uiText(
          "MQTT-Server: nur Hostname oder IPv4-Adresse, ohne Protokoll und Port eingeben.",
          "MQTT server: enter a hostname or IPv4 address without a protocol or port."));
      return false;
    }
  }
  // Reject access errors before touching any runtime setting or NVS key.
  const String requestedWifiSsid = webServer.arg("wifiSsid");
  const String requestedWifiPassword = webServer.arg("wifiPassword");
  const bool requestedOpenWifi = webServer.hasArg("wifiOpen");
  const String requestedOtaPassword = webServer.arg("otaPassword");
  const bool requestedOtaDisabled = webServer.hasArg("otaDisable");
  wifiSettingsError = "";
  otaSettingsError = "";
  if (!requestedWifiSsid.length() || requestedWifiSsid.length() > 32)
    wifiSettingsError = uiText("Der WLAN-Name muss 1 bis 32 Zeichen lang sein.",
        "The Wi-Fi name must contain 1 to 32 characters.");
  else if (!requestedOpenWifi && requestedWifiPassword.length() &&
      (requestedWifiPassword.length() < 8 || requestedWifiPassword.length() > 63))
    wifiSettingsError = uiText("Das WLAN-Passwort muss 8 bis 63 Zeichen lang sein.",
        "The Wi-Fi password must contain 8 to 63 characters.");
  if (!requestedOtaDisabled && requestedOtaPassword.length() &&
      (requestedOtaPassword.length() < 8 || requestedOtaPassword.length() > 63))
    otaSettingsError = uiText("Das OTA-Passwort muss 8 bis 63 Zeichen lang sein.",
        "The OTA password must contain 8 to 63 characters.");
  if (wifiSettingsError.length() || otaSettingsError.length()) {
    webServer.send(400, "text/plain; charset=utf-8",
        wifiSettingsError.length() ? wifiSettingsError : otaSettingsError);
    return false;
  }
  SiteProfiles stagedProfiles;
  if (!prepareSiteProfilesSubmission(stagedProfiles)) return siteProfilesError();
  const PsramBuffer profileBytes = stagedProfiles.encode();
  if (profileBytes.failed()) return siteProfilesError(503);
  wifiSettingsChanged = false;
  wifiSettingsError = "";
  otaSettingsChanged = false;
  otaSettingsError = "";
  settingsWritePreparing = true;
  vTaskDelay(pdMS_TO_TICKS(120));
  settingsWritePreparing = false;
  settingsWriteInProgress = true;
  if (xSemaphoreTake(preferencesMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
    if (preferences.putBytes("siteProfiles", profileBytes.c_str(), profileBytes.length()) != profileBytes.length()) {
      xSemaphoreGive(preferencesMutex); settingsWriteInProgress = false;
      return siteProfilesError(503);
    }
    if(requestedWindWarning!=windWarningEnabled.load(std::memory_order_relaxed) || requestedWindThreshold!=windWarningThreshold.load(std::memory_order_relaxed)){
      if(!preferences.putUShort("windWarnCfg",WindWarning::pack(requestedWindWarning,requestedWindThreshold))){
        xSemaphoreGive(preferencesMutex);settingsWriteInProgress=false;webServer.send(503,"text/plain","Wind warning settings could not be stored");return false;
      }
      windWarningThreshold.store(requestedWindThreshold,std::memory_order_relaxed);
      windWarningEnabled.store(requestedWindWarning,std::memory_order_relaxed);
    }
#if FLIGHTWALL_HAS_MATRIX
    if (requestedSimplePages != matrixSimplePages.load(std::memory_order_relaxed)) {
      if (!preferences.putBool("simplePages", requestedSimplePages)) {
        xSemaphoreGive(preferencesMutex); settingsWriteInProgress = false;
        webServer.send(503, "text/plain", "Matrix page profile could not be stored"); return false;
      }
      matrixSimplePages.store(requestedSimplePages, std::memory_order_relaxed);
    }
    if (requestedFinder != aircraftFinderEnabled.load(std::memory_order_relaxed)) {
      if (!preferences.putBool("aircraftFinder", requestedFinder)) {
        xSemaphoreGive(preferencesMutex);
        settingsWriteInProgress = false;
        webServer.send(503, "text/plain", "Aircraft finder setting could not be stored");
        return false;
      }
      aircraftFinderEnabled.store(requestedFinder, std::memory_order_relaxed);
    }
    if (requestedQuietDim != oldQuietDim) {
      if (!preferences.putBool("quietDim", requestedQuietDim)) {
        xSemaphoreGive(preferencesMutex);
        settingsWriteInProgress = false;
        webServer.send(503, "text/plain", "Quiet hours display mode could not be stored");
        return false;
      }
      quietMatrixDim.store(requestedQuietDim, std::memory_order_relaxed);
    }
#endif
    const int previousProfile = siteProfiles().active();
    siteProfiles().swap(stagedProfiles);

    String nextWifiPassword = wifiPassword;
    if (requestedOpenWifi) nextWifiPassword = "";
    else if (requestedWifiPassword.length()) nextWifiPassword = requestedWifiPassword;
    wifiSettingsChanged = requestedWifiSsid != wifiSsid || nextWifiPassword != wifiPassword;
    wifiSsid = requestedWifiSsid;
    wifiPassword = nextWifiPassword;
    String nextOtaPassword = requestedOtaDisabled ? String("") :
        requestedOtaPassword.length() ? requestedOtaPassword : otaPassword;
    if (nextOtaPassword != otaPassword) {
      otaPassword = nextOtaPassword;
      otaSettingsChanged = true;
    }
    uiEnglish = webServer.arg("uiLanguage") == "en";
#if FLIGHTWALL_HAS_MATRIX
    displayEnabled = webServer.hasArg("display");
    environmentIdleDisplayEnabled = webServer.hasArg("environmentIdle");
    matrixRainEnabled.store(webServer.hasArg("matrixRain"), std::memory_order_relaxed);
    if (hasBoard && board != airportBoardSetting.load(std::memory_order_relaxed)) {
      if (!preferences.putUInt("airportBoard", board)) {
        xSemaphoreGive(preferencesMutex);
        settingsWriteInProgress = false;
        webServer.send(503, "text/plain; charset=utf-8", "Airport board settings could not be stored");
        return false;
      }
      airportBoardSetting.store(board, std::memory_order_relaxed);
    }
    christmasIdleEnabled.store(webServer.hasArg("christmasIdle"), std::memory_order_relaxed);
    christmasPterosaurEnabled.store(webServer.hasArg("christmasPterosaur"), std::memory_order_relaxed);
    christmasUnicornEnabled.store(webServer.hasArg("christmasUnicorn"), std::memory_order_relaxed);
#endif
    statusLedBrightnessMode = constrain(
        webServer.arg("statusLedBrightness").toInt(), 0, 2);
    setStatusLedBrightness(statusLedBrightnessMode);
    mqttWeatherEnabled = webServer.hasArg("mqttWeather");
    quietHoursEnabled = webServer.hasArg("quietHours");
    uint16_t requestedQuietTime;
    if (parseTimeMinutes(webServer.arg("quietStart"), requestedQuietTime)) {
      quietHoursStartMinutes = requestedQuietTime;
    }
    if (parseTimeMinutes(webServer.arg("quietEnd"), requestedQuietTime)) {
      quietHoursEndMinutes = requestedQuietTime;
    }
#if FLIGHTWALL_HAS_MATRIX
    bootShowIp.store(webServer.hasArg("bootShowIp"), std::memory_order_relaxed);
    matrixReducedWidth.store(webServer.hasArg("matrixReducedWidth"), std::memory_order_relaxed);
    matrixOrientationMode.store(requestedOrientation, std::memory_order_relaxed);
    matrixAutoInvert.store(webServer.hasArg("matrixAutoInvert"), std::memory_order_relaxed);
    if (requestedOrientation != AutoMatrixOrientation::Auto)
      matrixRotation180.store(requestedOrientation == AutoMatrixOrientation::Rotated, std::memory_order_relaxed);
    brightnessButtonsEnabled.store(webServer.hasArg("brightnessButtonsEnabled"), std::memory_order_relaxed);
    automaticBrightnessEnabled = webServer.hasArg("autoLight");
#endif
    displayRadiusKm = constrain(webServer.arg("radius").toFloat(), 1.0f, 100.0f);

    farDirectionElevationDeg = constrain(
        webServer.arg("farElevation").toFloat(), 10.0f, 45.0f);
#if FLIGHTWALL_HAS_MATRIX
    lowLuxThreshold = constrain(webServer.arg("lowLux").toFloat(), 1.0f, 500.0f);
    highLuxThreshold = constrain(webServer.arg("highLux").toFloat(), 50.0f, 50000.0f);
    if (highLuxThreshold <= lowLuxThreshold) highLuxThreshold = lowLuxThreshold + 50.0f;
    customPageText = displayAscii(webServer.arg("customText"));
    customPageText.trim();
    if (customPageText.length() > 128) customPageText.remove(128);
    const int requestedCustomScrollSpeed =
        webServer.arg("customScrollSpeed").toInt();
    customScrollSpeed = requestedCustomScrollSpeed >= 0 &&
                                requestedCustomScrollSpeed <= 2
                            ? requestedCustomScrollSpeed
                            : 1;
#endif
    if (webServer.hasArg("radarSweepInterval"))
      radarSweepIntervalSeconds = constrain(webServer.arg("radarSweepInterval").toInt(), 0, 10);
    uint16_t requestedSweepDuration = 0;
    if (webServer.hasArg("radarSweepDuration") &&
        RadarSweep::parseSeconds(webServer.arg("radarSweepDuration").c_str(), requestedSweepDuration))
      radarSweepDurationMs.store(requestedSweepDuration, std::memory_order_relaxed);
    bool requestedSweepLine = false;
    if (webServer.hasArg("radarSweepStyle") &&
        RadarSweep::parseStyle(webServer.arg("radarSweepStyle").c_str(), requestedSweepLine))
      radarSweepLine.store(requestedSweepLine, std::memory_order_relaxed);
    radarSweepStarted = 0;
    radarSweepLastDraw = 0;
    radarTrailsEnabled = webServer.hasArg("radarTrails");
    radarHideGround.store(webServer.hasArg("radarHideGround"), std::memory_order_relaxed);
#if FLIGHTWALL_HAS_MATRIX
    radarShowRadius.store(webServer.hasArg("radarShowRadius"), std::memory_order_relaxed);
#endif
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32
    radarIdleEnabled.store(webServer.hasArg("radarIdleEnabled"), std::memory_order_relaxed);
#endif
    // Saving configuration starts a fresh trail, including source URL edits.
    if (radarTrailStorage) radarTrailStorage->tracker.clear();
    if (xSemaphoreTake(flightMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
      if (radarTrailStorage) {
        for (size_t i = 0; i < networkRadarPointCount; ++i)
          radarTrailStorage->network[i].trailCount = 0;
      }
      xSemaphoreGive(flightMutex);
    }
    String requestedAdsbUrl1 = webServer.arg("adsbUrl1");
    requestedAdsbUrl1.trim();
    if (requestedAdsbUrl1.startsWith("http://") ||
        requestedAdsbUrl1.startsWith("https://")) adsbUrl1 = requestedAdsbUrl1;
    String requestedAdsbUrl2 = webServer.arg("adsbUrl2");
    requestedAdsbUrl2.trim();
    if (requestedAdsbUrl2.isEmpty() || requestedAdsbUrl2.startsWith("http://") ||
        requestedAdsbUrl2.startsWith("https://")) adsbUrl2 = requestedAdsbUrl2;
    const int requestedAdsbSource =
        constrain(webServer.arg("activeAdsbSource").toInt(), 1, 3) - 1;
    activeAdsbSource = requestedAdsbSource == 1 && !adsbUrl2.length()
                           ? 0 : requestedAdsbSource;
    automaticAdsbFailover = webServer.hasArg("adsbFailover");
    if (!automaticAdsbFailover || !adsbSourceConfigured(currentAdsbSource)) {
      currentAdsbSource = activeAdsbSource;
      adsbFailoverSince = 0;
    }
    String requestedRouteUrl = webServer.arg("routeUrl");
    requestedRouteUrl.trim();
    if (requestedRouteUrl.startsWith("http://") ||
        requestedRouteUrl.startsWith("https://")) routeUrl = requestedRouteUrl;
    applyActiveSiteProfile(siteProfiles().selected(), previousProfile != siteProfiles().active());
    routesEnabled = webServer.hasArg("routesEnabled");
    adsbDbFallbackEnabled = webServer.hasArg("adsbDbFallback");
    hideSportAircraft = webServer.hasArg("hideSport");
    altitudeFilterEnabled = webServer.hasArg("altitudeFilter");
    maximumAltitudeFt = constrain(
        webServer.arg("maximumAltitude").toInt(), 1000, 100000);
    String requestedMqttHost = webServer.arg("mqttHost");
    requestedMqttHost.trim();
    if (requestedMqttHost != mqttHost ||
        constrain(webServer.arg("mqttPort").toInt(), 1, 65535) != mqttPort ||
        (webServer.hasArg("mqttTemperatureTopic") && webServer.arg("mqttTemperatureTopic") != mqttTemperatureTopic) ||
        (webServer.hasArg("mqttHumidityTopic") && webServer.arg("mqttHumidityTopic") != mqttHumidityTopic) ||
        (webServer.hasArg("mqttPressureTopic") && webServer.arg("mqttPressureTopic") != mqttPressureTopic) ||
        (webServer.hasArg("mqttWeatherElevation") && requestedMqttElevation != mqttWeatherElevationM))
      weatherTrendEpoch.fetch_add(1, std::memory_order_relaxed);
    if(requestedMqttHost!=mqttHost || constrain(webServer.arg("mqttPort").toInt(),1,65535)!=mqttPort || webServer.arg("windGustTopic")!=windGustTopic)
      windWarningResetRequested.store(true);
    if (validFlightWallHost(requestedMqttHost)) mqttHost = requestedMqttHost;
    mqttPort = constrain(webServer.arg("mqttPort").toInt(), 1, 65535);
    mqttUser = webServer.arg("mqttUser");
    mqttUser.trim();
    String requestedMqttPassword = webServer.arg("mqttPassword");
    if (requestedMqttPassword.length()) mqttPassword = requestedMqttPassword;
    windDirectionTopic = webServer.arg("windDirectionTopic");
    windSpeedTopic = webServer.arg("windSpeedTopic");
    windGustTopic = webServer.arg("windGustTopic");
    rainTopic = webServer.arg("rainTopic");
    windDirectionTopic.trim();
    windSpeedTopic.trim();
    windGustTopic.trim();
    rainTopic.trim();
    if(webServer.hasArg("mqttTemperatureTopic")){mqttTemperatureTopic=webServer.arg("mqttTemperatureTopic");mqttTemperatureTopic.trim();}
    if(webServer.hasArg("mqttHumidityTopic")){mqttHumidityTopic=webServer.arg("mqttHumidityTopic");mqttHumidityTopic.trim();}
    if(webServer.hasArg("mqttPressureTopic")){mqttPressureTopic=webServer.arg("mqttPressureTopic");mqttPressureTopic.trim();}
    if(webServer.hasArg("mqttDewPointTopic")){mqttDewPointTopic=webServer.arg("mqttDewPointTopic");mqttDewPointTopic.trim();}
    if(webServer.hasArg("mqttWeatherElevation"))mqttWeatherElevationM=requestedMqttElevation;
#if FLIGHTWALL_HAS_MATRIX
    smoothTransitions = webServer.hasArg("smooth");
    bool anyPageEnabled = false;
    for (uint8_t page = 0; page < PAGE_COUNT; ++page) {
      pageEnabled[page] = webServer.hasArg("page" + String(page) + "On");
      anyPageEnabled |= pageEnabled[page];
      pageDurationMs[page] = constrain(
          webServer.arg("page" + String(page) + "Sec").toInt(), 2L, 60L) * 1000UL;
    }
    if (!anyPageEnabled) pageEnabled[0] = true;
    bool usedPages[PAGE_COUNT] = {};
    bool validOrder = true;
    for (uint8_t slot = 0; slot < PAGE_COUNT; ++slot) {
      const int page = webServer.arg("order" + String(slot)).toInt();
      if (page < 0 || page >= PAGE_COUNT || usedPages[page]) validOrder = false;
      else {
        pageOrder[slot] = page;
        usedPages[page] = true;
      }
    }
    if (!validOrder) {
      for (uint8_t page = 0; page < PAGE_COUNT; ++page) pageOrder[page] = page;
    }
    const int requestedBrightness = webServer.arg("brightness").toInt();
    if (requestedBrightness >= 0 && requestedBrightness < BRIGHTNESS_LEVEL_COUNT) {
      manualBrightnessIndex = requestedBrightness;
    }
#endif
#if FLIGHTWALL_HAS_MATRIX
    preferences.putBool("displayOn", displayEnabled);
#endif
    preferences.putUChar("statusLed", statusLedBrightnessMode);
    if (wifiSettingsChanged) {
      preferences.putString("wifiSsid", wifiSsid);
      preferences.putString("wifiPass", wifiPassword);
    }
    if (otaSettingsChanged) preferences.putString("otaPass", otaPassword);
    preferences.putBool("uiEnglish", uiEnglish);
#if FLIGHTWALL_HAS_MATRIX
    preferences.putBool("envIdle", environmentIdleDisplayEnabled);
    preferences.putBool("matrixRain", matrixRainEnabled.load(std::memory_order_relaxed));
    preferences.putBool("xmasIdle", christmasIdleEnabled.load(std::memory_order_relaxed));
    preferences.putBool("xmasPtero", christmasPterosaurEnabled.load(std::memory_order_relaxed));
    preferences.putBool("xmasUnicorn", christmasUnicornEnabled.load(std::memory_order_relaxed));
#endif
    preferences.putBool("mqttOn", mqttWeatherEnabled);
    preferences.putString("mqttHost", mqttHost);
    preferences.putUShort("mqttPort", mqttPort);
    preferences.putString("mqttUser", mqttUser);
    preferences.putString("mqttPass", mqttPassword);
    preferences.putString("windDirTop", windDirectionTopic);
    preferences.putString("windSpdTop", windSpeedTopic);
    preferences.putString("windGstTop", windGustTopic);
    preferences.putString("rainTop", rainTopic);
    preferences.putString("mqttTempTop", mqttTemperatureTopic);
    preferences.putString("mqttHumTop", mqttHumidityTopic);
    preferences.putString("mqttPresTop", mqttPressureTopic);
    preferences.putString("mqttDewTop", mqttDewPointTopic);
    preferences.putFloat("mqttElevM",mqttWeatherElevationM);
    preferences.putBool("quietOn", quietHoursEnabled);
    preferences.putUShort("quietStart", quietHoursStartMinutes);
    preferences.putUShort("quietEnd", quietHoursEndMinutes);
#if FLIGHTWALL_HAS_MATRIX
    preferences.putBool("bootIp", bootShowIp.load(std::memory_order_relaxed));
    preferences.putBool("matrixNarrow", matrixReducedWidth.load(std::memory_order_relaxed));
    preferences.putBool("matrixRotate", matrixRotation180.load(std::memory_order_relaxed));
    preferences.putUChar("orientMode", matrixOrientationMode.load(std::memory_order_relaxed));
    preferences.putBool("orientInvert", matrixAutoInvert.load(std::memory_order_relaxed));
    preferences.putBool("brightButtons", brightnessButtonsEnabled.load(std::memory_order_relaxed));
    preferences.putBool("autoLight", automaticBrightnessEnabled);
    preferences.putUChar("brightness", manualBrightnessIndex);
    preferences.putFloat("lowLux", lowLuxThreshold);
    preferences.putFloat("highLux", highLuxThreshold);
#endif
    preferences.putFloat("radiusKm", displayRadiusKm);
    preferences.putFloat("observerElevM", observerElevationM);
    preferences.putFloat("farAngle", farDirectionElevationDeg);
    preferences.putString("adsbUrl", adsbUrl1);
    preferences.putString("adsbUrl2", adsbUrl2);
    preferences.putUChar("adsbActive", activeAdsbSource);
    preferences.putBool("adsbFailover", automaticAdsbFailover);
    preferences.putString("routeUrl", routeUrl);
    preferences.putString("siteName", siteName);
    preferences.putDouble("siteLat", siteLatitude);
    preferences.putDouble("siteLon", siteLongitude);
    preferences.putFloat("heading", viewHeading);
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
    matrixLargeLayout.store(requestedLayout, std::memory_order_relaxed);
    preferences.putUChar("largeLayout", requestedLayout);
    matrixIdleRadar.store(requestedIdleRadar, std::memory_order_relaxed);
    preferences.putUChar("idleRadar", requestedIdleRadar);
    matrixRadarLabels.store(requestedRadarLabels, std::memory_order_relaxed);
    preferences.putUChar("radarLabels", requestedRadarLabels);
#endif
    preferences.putBool("radarTrails", radarTrailsEnabled);
    preferences.putBool("radarHideGnd", radarHideGround.load(std::memory_order_relaxed));
#if FLIGHTWALL_HAS_MATRIX
    preferences.putBool("radarRadius", radarShowRadius.load(std::memory_order_relaxed));
#endif
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32
    preferences.putBool("radarIdle", radarIdleEnabled.load(std::memory_order_relaxed));
#endif
    preferences.putUChar("radarSweepSec", radarSweepIntervalSeconds);
    preferences.putBool("radarSweepLine", radarSweepLine.load(std::memory_order_relaxed));
    preferences.putUShort("radarSweepMs", radarSweepDurationMs.load(std::memory_order_relaxed));
    preferences.putBool("routesOn", routesEnabled);
    preferences.putBool("routeFallback", adsbDbFallbackEnabled);
    preferences.putBool("hideSport", hideSportAircraft);
    preferences.putBool("altFilter", altitudeFilterEnabled);
    preferences.putInt("maxAltFt", maximumAltitudeFt);
#if FLIGHTWALL_HAS_MATRIX
    preferences.putString("customText", customPageText);
    preferences.putUChar("customSpd", customScrollSpeed);
    preferences.putBool("smooth", smoothTransitions);
    for (uint8_t page = 0; page < PAGE_COUNT; ++page) {
      preferences.putBool(("p" + String(page) + "On").c_str(), pageEnabled[page]);
      preferences.putUInt(("p" + String(page) + "Ms").c_str(), pageDurationMs[page]);
      preferences.putUChar(("order" + String(page)).c_str(), pageOrder[page]);
    }
#endif
    xSemaphoreGive(preferencesMutex);
  } else { settingsWriteInProgress = false; return siteProfilesError(503); }
  settingsWriteInProgress = false;
  routedFlight = "";
  ++mqttConfigRevision;
  mqttConnected = false;
  lastMqttAttempt = 0;
  resetPageTransition();
  if (wifiSettingsChanged || otaSettingsChanged)
    manualRebootAt = millis() + 2500;
  return true;
}


void handleWebSave() {
  if (webServer.hasArg("siteName")) {
    const String requested = webServer.arg("siteName");
    if (!validSiteName(requested.c_str(), requested.length())) {
      webServer.send(400, "text/plain; charset=utf-8",
                     uiText("Standortbezeichnung ungültig (maximal 48 Zeichen).",
                            "Invalid site description (maximum 48 characters)."));
      return;
    }
  }
  if (!applyWebSettings()) return;
  if (wifiSettingsError.length()) {
    webServer.send(400, "text/html; charset=utf-8",
        String("<!doctype html><html lang='") + (uiEnglish ? "en" : "de") +
        "'><meta name='viewport' content='width=device-width'>"
        "<body style='font:18px system-ui;max-width:600px;margin:40px auto'>"
        "<h1>" + uiText("WLAN-Einstellungen ungültig",
                         "Invalid Wi-Fi settings") +
        "</h1><p>" + htmlEscape(wifiSettingsError) +
        "</p><p><a href='/config'>" + uiText("Zurück", "Back") +
        "</a></p></body></html>");
    return;
  }
  if (otaSettingsError.length()) {
    webServer.send(400, "text/html; charset=utf-8",
        String("<!doctype html><html lang='") + (uiEnglish ? "en" : "de") +
        "'><meta name='viewport' content='width=device-width'>"
        "<body style='font:18px system-ui;max-width:600px;margin:40px auto'>"
        "<h1>" + uiText("OTA-Einstellungen ungültig",
                         "Invalid OTA settings") +
        "</h1><p>" + htmlEscape(otaSettingsError) +
        "</p><p><a href='/config'>" + uiText("Zurück", "Back") +
        "</a></p></body></html>");
    return;
  }
  if(webServer.header("X-FlightWall-Config")=="1") {
    webServer.sendHeader("Cache-Control","no-store");
    webServer.send(200,"application/json",String("{\"ok\":true,\"restart\":")+
        ((wifiSettingsChanged||otaSettingsChanged)?"true}":"false}"));
    return;
  }
  if (wifiSettingsChanged || otaSettingsChanged) {
    webServer.send(200, "text/html; charset=utf-8",
        String("<!doctype html><html lang='") + (uiEnglish ? "en" : "de") +
        "'><meta name='viewport' content='width=device-width'>"
        "<body style='font:18px system-ui;max-width:600px;margin:40px auto'>" +
        "<h1>" + uiText("Einstellungen gespeichert", "Settings saved") +
        "</h1><p>" + uiText(
            "Der ESP startet neu, damit die Netzwerkdienste die Änderung übernehmen.",
            "The ESP restarts so the network services can apply the change.") +
        "</p></body></html>");
    return;
  }
  webServer.sendHeader("Location", "/config");
  webServer.send(303, "text/plain", uiText("Gespeichert", "Saved"));
}


String requestedRouteCacheCallsign() {
  String callsign = webServer.arg("callsign");
  callsign.trim();
  callsign.toUpperCase();
  if (callsign.isEmpty() || callsign.length() > 12) return "";
  for (size_t index = 0; index < callsign.length(); ++index) {
    if (!isAlphaNumeric(callsign[index])) return "";
  }
  return callsign;
}


void beginRouteCacheMutation() {
  routeCacheWritePreparing = true;
  vTaskDelay(pdMS_TO_TICKS(120));
  routeCacheWriteInProgress = true;
}


void endRouteCacheMutation() {
  routeCacheWriteInProgress = false;
  routeCacheWritePreparing = false;
}


void redirectToRouteCache() {
  webServer.sendHeader("Location", "/status#routeCache");
  webServer.send(303, "text/plain; charset=utf-8",
                 uiText("Routencache aktualisiert", "Route cache updated"));
}

bool prepareManualNetworkJob(ManualJobKind kind) {
  if (manualNetworkJob.queued || manualNetworkJob.running) {
    webServer.sendHeader("Retry-After", "1");
    webServer.send(409, "text/plain; charset=utf-8",
                   uiText("Ein Verbindungstest läuft bereits.", "A connection test is already running."));
    return false;
  }
  if (kind != ManualJobKind::Mqtt) noteWebMutation();
  uint32_t id = manualNetworkJob.id + 1;
  manualNetworkJob = {};
  manualNetworkJob.id = id ? id : 1;
  manualNetworkJob.kind = kind;
  manualNetworkJob.queued = true;
  return true;
}

void redirectToManualNetworkJob() {
  webServer.sendHeader("Location", "/request-result?id=" + String(manualNetworkJob.id));
  webServer.send(303, "text/plain; charset=utf-8", uiText("Test gestartet", "Test started"));
}

void handleManualNetworkJobResult() {
  const uint32_t id = strtoul(webServer.arg("id").c_str(), nullptr, 10);
  webServer.sendHeader("Cache-Control", "no-store");
  if (!id || id != manualNetworkJob.id) {
    webServer.send(410, "text/plain; charset=utf-8", uiText("Testergebnis nicht mehr verfügbar.", "Test result expired."));
  } else if (manualNetworkJob.done) {
    sendPsramResponse("text/html; charset=utf-8", manualNetworkJob.page, 0, SIZE_MAX, manualNetworkJob.status);
  } else {
    webServer.send(202, "text/html; charset=utf-8",
        String("<!doctype html><html><meta name='viewport' content='width=device-width'><body style='font:18px system-ui;margin:30px'><p>") +
        uiText("Verbindungstest läuft. Andere Seiten bleiben bedienbar.", "Connection test running. Other pages remain available.") +
        (manualNetworkJob.kind == ManualJobKind::Route
            ? uiText(" adsb.im-Anfragen werden mindestens 30 Sekunden gesammelt.", " adsb.im requests are collected for at least 30 seconds.") : "") +
        "</p><p><a href='/status'>Status</a> · <a href='/config'>" + uiText("Konfiguration", "Configuration") +
        "</a></p><script>setTimeout(()=>location.reload(),1000)</script></body></html>");
  }
}


void handleRouteCacheDelete() {
  const String callsign = requestedRouteCacheCallsign();
  if (callsign.isEmpty()) {
    webServer.send(400, "text/plain; charset=utf-8",
                   uiText("Ungültiges Callsign", "Invalid callsign"));
    return;
  }
  beginRouteCacheMutation();
  routeClient.removeCacheEntry(callsign);
  endRouteCacheMutation();
  if (routedFlight == callsign) {
    currentRoute = {};
    currentRoute.status = "not_found";
  }
  redirectToRouteCache();
}


void handleRouteCacheRefresh() {
  const String callsign = requestedRouteCacheCallsign();
  if (callsign.isEmpty()) {
    webServer.send(400, "text/plain; charset=utf-8",
                   uiText("Ungültiges Callsign", "Invalid callsign"));
    return;
  }
  if (routedFlight != callsign) {
    webServer.send(409, "text/plain; charset=utf-8",
                   uiText("Nur die aktuell beobachtete Route kann sofort neu geladen werden.",
                          "Only the currently observed route can be refreshed immediately."));
    return;
  }
  beginRouteCacheMutation();
  routeClient.removeCacheEntry(callsign);
  endRouteCacheMutation();
  routedFlight = "";
  currentRoute = {};
  lastRouteAttempt = 0;
  pollRequested = true;
  redirectToRouteCache();
}


void handleRouteCacheClear() {
  beginRouteCacheMutation();
  routeClient.clearCache();
  endRouteCacheMutation();
  redirectToRouteCache();
}


void handleAdsbTest() {
  // Test saved sources only; never apply unrelated draft form settings.
  if (!prepareManualNetworkJob(ManualJobKind::Adsb)) return;
  redirectToManualNetworkJob();
}


void handleEmergencyTest() {
  String code = webServer.arg("emergencyTestCode");
  if (!isEmergencySquawk(code)) code = "7700";
  emergencyTestCode = code;
  emergencyTestCount = constrain(webServer.arg("emergencyTestCount").toInt(), 1, 3);
  emergencyTestUntil = millis() + EMERGENCY_TEST_DURATION_MS;
  selectedEmergencyHex = "";
  emergencySelectionStarted = 0;
  pollRequested = true;
  webServer.sendHeader("Location", "/status");
  webServer.send(303, "text/plain; charset=utf-8", uiText("Notfalltest gestartet", "Emergency test started"));
}


void handleStopEmergencyTest() {
  emergencyTestCount = 0;
  emergencyTestCode = "";
  emergencyTestUntil = 0;
  selectedEmergencyHex = "";
  emergencySelectionStarted = 0;
  pollRequested = true;
  webServer.sendHeader("Location", "/status");
  webServer.send(303, "text/plain; charset=utf-8", uiText("Notfalltest beendet", "Emergency test stopped"));
}


// Escape directly into PSRAM, including untrusted provider JSON. Never make
// an Arduino String copy of an entire response just to display it.
void appendRouteTestHtmlText(PsramBuffer &html, const char *text) {
  for (; *text; ++text) {
    switch (*text) {
      case '&': html += "&amp;"; break;
      case '<': html += "&lt;"; break;
      case '>': html += "&gt;"; break;
      case '"': html += "&quot;"; break;
      case '\'': html += "&#39;"; break;
      default: html += *text;
    }
  }
}

void appendRouteTestResponseHtml(PsramBuffer &html,
                                 const RouteTestResponse &response,
                                 const char *title) {
  if (!response.attempted) return;
  html += "<section><h2>";
  appendRouteTestHtmlText(html, title);
  html += "</h2><p>";
  appendRouteTestHtmlText(html, response.source.c_str());
  char code[24];
  snprintf(code, sizeof(code), " · HTTP %d", response.httpCode);
  html += code;
  html += "</p><dl><dt>";
  html += uiText("Zurückgegebenes Callsign", "Returned callsign");
  html += "</dt><dd>";
  appendRouteTestHtmlText(html, response.returnedCallsign.isEmpty() ? "-" : response.returnedCallsign.c_str());
  html += "</dd><dt>";
  html += uiText("Gelieferte Route", "Returned route");
  html += "</dt><dd>";
  appendRouteTestHtmlText(html, response.routeCodes.isEmpty() ? "-" : response.routeCodes.c_str());
  html += "</dd><dt>Status</dt><dd>";
  appendRouteTestHtmlText(html, response.status.c_str());
  html += "</dd></dl>";
  if (!response.error.isEmpty()) {
    html += "<p>";
    appendRouteTestHtmlText(html, response.error.c_str());
    html += "</p>";
  }
  if (response.captureFailed) {
    html += uiText("<p>Antwort konnte nicht im PSRAM erfasst werden.</p>",
                   "<p>Could not capture the response in PSRAM.</p>");
  } else if (response.json.length()) {
    html += response.rawBody
        ? uiText("<details open><summary>Fehlerantwort des Dienstes</summary><pre>",
                 "<details open><summary>Service error response</summary><pre>")
        : uiText("<details open><summary>Dekodierte JSON-Antwort</summary><pre>",
                 "<details open><summary>Decoded JSON response</summary><pre>");
    appendRouteTestHtmlText(html, response.json.c_str());
    html += "</pre></details>";
    if (response.truncated)
      html += uiText("<p>Antwortanzeige nach 8192 Bytes gekürzt.</p>",
                     "<p>Response display truncated after 8192 bytes.</p>");
  } else {
    html += uiText("<p>Keine dekodierte JSON-Antwort erfasst.</p>",
                   "<p>No decoded JSON response captured.</p>");
  }
  html += "</section>";
}

bool otaAuthenticated();

void handleMqttTest() {
  if (!otaAuthenticated()) return;
  MqttSettings settings=storedMqttSettings();
  if(webServer.hasArg("mqttHost"))settings.host=webServer.arg("mqttHost");
  settings.host.trim();
  if(webServer.hasArg("mqttPort")){
    int port=webServer.arg("mqttPort").toInt();
    if(port<1 || port>65535){webServer.send(400,"text/plain","Invalid MQTT port");return;}settings.port=port;
  }
  if(webServer.hasArg("mqttUser"))settings.user=webServer.arg("mqttUser");
  settings.user.trim();
  if(webServer.hasArg("mqttPassword") && webServer.arg("mqttPassword").length())settings.password=webServer.arg("mqttPassword");
  const char *names[]={"windDirectionTopic","windSpeedTopic","windGustTopic","rainTopic","mqttTemperatureTopic","mqttHumidityTopic","mqttPressureTopic","mqttDewPointTopic"};
  bool valid=validFlightWallHost(settings.host) && settings.host.length()<=96 && settings.user.length()<=64 && settings.password.length()<=96;
  for(unsigned i=0;i<MQTT_TOPIC_COUNT;++i){
    if(webServer.hasArg(names[i]))settings.topics[i]=webServer.arg(names[i]);
    if(settings.topics[i].length()>128)valid=false;
    if(i>=4 && !validMqttClimateTopic(settings.topics[i]))valid=false;
    for(size_t n=0;n<settings.topics[i].length();++n)if(static_cast<uint8_t>(settings.topics[i][n])<32)valid=false;
  }
  if(!valid){webServer.send(400,"text/plain; charset=utf-8",uiText("Ungültige MQTT-Testwerte.","Invalid MQTT test settings."));return;}
  if(!prepareManualNetworkJob(ManualJobKind::Mqtt))return;
  requestedMqttTest=std::move(settings);mqttTestRevision=applicationRevision;
  redirectToManualNetworkJob();
}

void handleRouteTest() {
  if (!prepareManualNetworkJob(ManualJobKind::Route)) return;
  String callsign = webServer.arg("routeTestCallsign");
  callsign.trim();
  callsign.toUpperCase();
  bool valid = callsign.length() >= 3 && callsign.length() <= 10;
  for (size_t index = 0; valid && index < callsign.length(); ++index) {
    valid = isAlphaNumeric(callsign[index]);
  }
  if (!valid) callsign = "DLH123";

  String testUrl = webServer.arg("routeUrl");
  testUrl.trim();
  if (!testUrl.startsWith("http://") && !testUrl.startsWith("https://"))
    testUrl = routeUrl;
  manualNetworkJob.callsign = callsign;
  manualNetworkJob.url = testUrl;
  manualNetworkJob.latitude = siteLatitude;
  manualNetworkJob.longitude = siteLongitude;
  manualNetworkJob.fallback = adsbDbFallbackEnabled;
  redirectToManualNetworkJob();
}

bool runRouteTestJob() {
  const String callsign = manualNetworkJob.callsign;
  const String testUrl = manualNetworkJob.url;
  routeClient.configure(true, testUrl, manualNetworkJob.fallback);
  RouteResult result;
  if (manualNetworkJob.revision != applicationRevision) {
    routeClient.cancelTest();
    result.error = uiText("Abfrage durch eine neuere Bedienaktion abgebrochen.", "Query superseded by a newer action.");
  } else {
    NetworkPhaseScope phase(NetworkPhase::Route);
    RouteContext routeContext;
    routeContext.hasPosition = true;
    routeContext.latitude = manualNetworkJob.latitude;
    routeContext.longitude = manualNetworkJob.longitude;
    routeClient.processPending();
    if (!networkOperationCancelled()) result = routeClient.test(callsign, routeContext);
    else routeClient.cancelTest();
  }
  if (!networkOperationCancelled() && result.status == "pending") return false;
  routeClient.configure(routesEnabled, routeUrl, adsbDbFallbackEnabled);
  if (networkOperationCancelled()) result.error = uiText("Abfrage durch eine neuere Bedienaktion abgebrochen.", "Query superseded by a newer action.");
  lastRouteError = result.error;
  const bool reachable = result.error.isEmpty();
  String detail;
  if (!reachable) {
    detail = String(uiText("Fehler: ", "Error: ")) + htmlEscape(result.error);
  } else if (result.found()) {
    detail = "Route: <b>" + htmlEscape(result.routeCodes) + "</b>";
    if (result.routeNames.length()) {
      detail += " (" + htmlEscape(result.routeNames) + ")";
    }
    if (result.airlineCode.length())
      detail += "<br>Airline-Code: <b>" +
                htmlEscape(result.airlineCode) + "</b>";
    if (result.source.length())
      detail += "<br>" + String(uiText("Quelle: ", "Source: ")) +
                "<b>" + htmlEscape(result.source) + "</b>";
  } else {
    detail = uiText("Dienst erreichbar, aber keine Route für dieses Callsign gefunden.",
                    "Service reachable, but no route found for this callsign.");
    if (result.source.length())
      detail += "<br>" + String(uiText("Letzte Quelle: ", "Last source: ")) +
                "<b>" + htmlEscape(result.source) + "</b>";
  }
  PsramBuffer page;
  page += "<!doctype html><html lang='";
  page += uiEnglish ? "en" : "de";
  page += "'><meta name='viewport' content='width=device-width'>"
          "<style>body{font:18px system-ui;max-width:800px;margin:40px auto;padding:16px}"
          "section{border-top:1px solid #888;margin-top:24px}h2{font-size:1.1em}"
          "pre{white-space:pre-wrap;overflow-wrap:anywhere;font-size:14px}dd{overflow-wrap:anywhere}</style><body><h1>";
  page += uiText("Routendienst-Test", "Route service test");
  page += "</h1><p>";
  page += uiText("Direkte Abfrage ohne Cache für ", "Direct query without cache for ");
  page += "<b>";
  page += htmlEscape(callsign);
  page += "</b>.</p><p>";
  page += detail;
  page += "</p><p>";
  page += uiText("Prüfposition: Controllerstandort ", "Validation position: controller location ");
  page += String(manualNetworkJob.latitude, 6);
  page += " / ";
  page += String(manualNetworkJob.longitude, 6);
  page += "</p>";
  appendRouteTestResponseHtml(page, routeClient.testResponse(false), uiText("Hauptdienst", "Primary service"));
  appendRouteTestResponseHtml(page, routeClient.testResponse(true), "ADSBDB");
  page += "<p><a href='/config'>";
  page += uiText("Zurück", "Back");
  page += "</a></p></body></html>";
  manualNetworkJob.page = std::move(page);
  manualNetworkJob.status = reachable ? 200 : 502;
  routeClient.clearTestResponses();
  return true;
}

void runManualNetworkJob() {
  if(manualNetworkJob.kind==ManualJobKind::Mqtt)return;
  if (!manualNetworkJob.running) manualNetworkJob.revision = applicationRevision;
  manualNetworkJob.running = true;
  operationRevision = applicationRevision;
  if (manualNetworkJob.kind == ManualJobKind::Route) {
    if (!runRouteTestJob()) return;
  } else {
    const bool success = fetchLocalFlight();
    if(!success && adsbPollDeferred)return;
    manualNetworkJob.page = "<!doctype html><html><meta name='viewport' content='width=device-width'><body><h1>ADS-B-Test</h1><p>";
    manualNetworkJob.page += success ? uiText("Verbindung erfolgreich.", "Connection successful.")
                                    : uiText("Verbindung fehlgeschlagen oder durch neuere Einstellungen abgebrochen.", "Connection failed or superseded by newer settings.");
    if (!success) manualNetworkJob.page += htmlEscape(networkLastError);
    manualNetworkJob.page += "</p><a href='/config'>";
    manualNetworkJob.page += uiText("Zurück", "Back");
    manualNetworkJob.page += "</a></body></html>";
    manualNetworkJob.status = success ? 200 : 502;
  }
  manualNetworkJob.queued = false;
  manualNetworkJob.running = false;
  manualNetworkJob.done = true;
}


void handleWebDisplay() {
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.send(200, "text/html; charset=utf-8", webDisplayPage(uiEnglish));
}


void handleFlightTracking() {
 webServer.sendHeader("Cache-Control","no-store");
 if(webServer.method()==HTTP_POST){
  if(!otaAuthenticated())return;
  if(webServer.header("X-FlightWall-Tracking")!="1"){webServer.send(403,"application/json","{\"error\":\"Request header missing\"}");return;}
  const String action=webServer.arg("action");
  if(action=="stop"){stopFlightTracking();manualAircraftSelection.clear();noteWebMutation();}
  else if(action=="start"||action=="current"){
   String call=webServer.arg("callsign"),minutes=webServer.arg("minutes");
   if(action=="current"){
    if(xSemaphoreTake(flightMutex,pdMS_TO_TICKS(100))==pdTRUE){call=networkFlight.available&&networkFlight.flight!=networkFlight.hex?networkFlight.flight:String("");xSemaphoreGive(flightMutex);}
    else{webServer.send(503,"application/json","{\"error\":\"Current aircraft unavailable\"}");return;}
   }
   bool valid=minutes.length()>0&&minutes.length()<=4;
   for(size_t i=0;i<minutes.length();++i)valid=valid&&isDigit(minutes[i]);
   char normalized[13];
   if(!valid||minutes.toInt()>1440||!FlightTracking::normalize(call.c_str(),normalized,sizeof(normalized))){webServer.send(400,"application/json","{\"error\":\"ADS-B callsign (3-12 letters/digits) and duration 0-1440 min required\"}");return;}
   if(!trackedAircraft.available()){webServer.send(503,"application/json","{\"error\":\"Tracking PSRAM unavailable\"}");return;}
   stopFlightTracking();flightTracker.start(normalized,millis(),minutes.toInt());
   trackedAircraft[0]={};trackingPlace={};trackingAirport[0]=0;trackingLocalSeen=trackingLastQuery=0;
   trackingAlternate=false;trackingHttp=0;trackingSource="";trackingError="";
   manualAircraftSelection.clear();publishTrackingView();noteWebMutation();
  }else{webServer.send(400,"application/json","{\"error\":\"Unknown tracking action\"}");return;}
 }
 PsramBuffer json;appendFlightTrackingJson(json);sendPsramResponse("application/json",json);
}

void handleRadarSelection() {
  webServer.sendHeader("Cache-Control", "no-store");
  if (!webServer.hasArg("id")) {
    webServer.send(400, "application/json", "{\"ok\":false}"); return;
  }
  const String id = webServer.arg("id");
  if (!id.length()) {
    stopFlightTracking();
    manualAircraftSelection.clear();
#if FLIGHTWALL_HAS_MATRIX
    finderRequestRevision.fetch_add(1, std::memory_order_release);
#endif
    noteWebMutation();
    webServer.send(200, "application/json", "{\"ok\":true}"); return;
  }
  bool valid = id.length() == 16;
  for (size_t i = 0; i < id.length(); ++i) valid = valid && isxdigit(static_cast<unsigned char>(id[i]));
  const uint64_t identity = valid ? strtoull(id.c_str(), nullptr, 16) : 0;
  if (!identity) { webServer.send(400, "application/json", "{\"ok\":false}"); return; }
  bool found = false;
  if (xSemaphoreTake(flightMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    if (networkLastSuccessfulPoll && uint32_t(millis() - networkLastSuccessfulPoll) <= 15000U)
      for (size_t i = 0; i < networkRadarPointCount; ++i)
        if (networkRadarPoints[i].identity == identity &&
            radarGroundVisible(networkRadarPoints[i].flags & RADAR_POINT_GROUND)) { found = true; break; }
    xSemaphoreGive(flightMutex);
  }
  if (!found) { webServer.send(409, "application/json", "{\"ok\":false}"); return; }
  stopFlightTracking();
  manualAircraftSelection.select(identity, millis());
#if FLIGHTWALL_HAS_MATRIX
  finderRequestedAt.store(millis(), std::memory_order_relaxed);
  finderRequestRevision.fetch_add(1, std::memory_order_release);
#endif
  noteWebMutation();
  webServer.send(200, "application/json", "{\"ok\":true}");
}


void handleDisplayApi() {
  FlightData shown;
  static RadarPoint webRadarPoints[RADAR_POINT_LIMIT];
  size_t webRadarPointCount = 0;
  String error;
  uint32_t updated = 0;
  if (xSemaphoreTake(flightMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    shown = networkFlight;
    webRadarPointCount = min(networkRadarPointCount, RADAR_POINT_LIMIT);
    for (size_t index = 0; index < webRadarPointCount; ++index)
      webRadarPoints[index] = networkRadarPoints[index];
    if (radarTrailStorage) radarTrailStorage->publishWeb(webRadarPointCount);
    error = networkLastError;
    updated = shown.tracked?networkTrackingView.seenAt:networkLastSuccessfulPoll;
    xSemaphoreGive(flightMutex);
  }
  if(shown.tracked && !flightTracker.fresh(millis()))shown.available=false;
  if(shown.tracked && shown.available){
    const auto nav=currentTrackingNavigation();shown.distanceKm=nav.distanceKm;shown.bearing=nav.bearing;
    shown.relativeBearing=nav.relative;shown.courseDegrees=nav.course;shown.direction=TrackingNavigation::compass(nav.bearing,uiEnglish);
  }
  PsramBuffer json;
  json.reserve(25000);
  json = PsramBuffer("{\"language\":\"") + String(uiEnglish ? "en" : "de") +
         "\",\"device_variant\":\"" + jsonEscape(DEVICE_VARIANT) +
         "\",\"web_radar\":" +
             String("true") +
         ",\"age_seconds\":" +
         (updated ? String((millis() - updated) / 1000) : "null") +
         ",\"error\":\"" + jsonEscape(error) + "\"" +
         ",\"site_name\":\"" + jsonEscape(siteName) + "\"" +
         ",\"custom_text\":\"" + jsonEscape(customPageText) + "\"" +
         ",\"custom_scroll_speed\":\"" + customScrollSpeedName() + "\"" +
         ",\"radar_sweep_style\":\"" + RadarSweep::styleName(radarSweepLine.load(std::memory_order_relaxed)) + "\"" +
         ",\"radar_sweep_duration_ms\":" + String(radarSweepDurationMs.load(std::memory_order_relaxed)) +
         ",\"radar_sweep_interval_seconds\":" +
             String(radarSweepIntervalSeconds) +
         ",\"page_enabled\":[";
  for (uint8_t page = 0; page < PAGE_COUNT; ++page) {
    if (page) json += ',';
    json += pageEnabled[page] ? "true" : "false";
  }
  json += "],\"page_order\":[";
  for (uint8_t slot = 0; slot < PAGE_COUNT; ++slot) {
    if (slot) json += ',';
    json += String(pageOrder[slot]);
  }
  json += "],\"page_duration_ms\":[";
  for (uint8_t page = 0; page < PAGE_COUNT; ++page) {
    if (page) json += ',';
    json += String(pageDurationMs[page]);
  }
  json += PsramBuffer("],\"radar_trails_enabled\":") + String(radarTrailsEnabled ? "true" : "false") +
          ",\"radar_hide_ground\":" + String(radarHideGround.load(std::memory_order_relaxed) ? "true" : "false") +
          ",\"radar_trails_available\":" + String(radarTrailStorage ? "true" : "false") +
          ",\"radar\":{\"radius_km\":" + String(displayRadiusKm, 1) +
          ",\"view_heading\":" + String(viewHeading, 1) +
          ",\"points\":[";
  bool firstRadarPoint = true;
  for (size_t index = 0; index < webRadarPointCount; ++index) {
    if (!radarGroundVisible(webRadarPoints[index].flags & RADAR_POINT_GROUND)) continue;
    int16_t webX = 0, webY = 0;
    if (!radarPointCoordinates(webRadarPoints[index].distanceKm,
                              webRadarPoints[index].bearing, webX, webY)) continue;
    if (!firstRadarPoint) json += ',';
    firstRadarPoint = false;
    json += '[';
    json += String(webRadarPoints[index].distanceKm, 2) + ',' +
            String(webRadarPoints[index].bearing, 1) + ',' +
            String(webRadarPoints[index].flags);
    json += ",[";
    bool firstDot = true;
    const auto *trail = radarTrailStorage ? &radarTrailStorage->webConsumer[index] : nullptr;
    if (radarTrailsEnabled && trail) for (uint8_t j = 0; j < trail->trailCount; ++j) {
      const auto &dot = trail->trail[j];
      const uint32_t age = millis() - dot.time;
      if (age >= RadarTrails::LifetimeMs || dot.y < 0 || dot.y >= 32) continue;
      if (!firstDot) json += ',';
      firstDot = false;
      json += '[' + String(dot.x) + ',' + String(dot.y) + ',' +
              String(RadarTrails::LifetimeMs - age) + ']';
    }
    char identity[17];
    snprintf(identity, sizeof(identity), "%016llx", static_cast<unsigned long long>(webRadarPoints[index].identity));
    json += "],\"" + String(identity) + "\"]";
  }
  const uint32_t remaining = manualAircraftSelection.remainingMs(millis());
  char manualIdentity[17];
  snprintf(manualIdentity, sizeof(manualIdentity), "%016llx",
      static_cast<unsigned long long>(manualAircraftSelection.identity(millis())));
  json += "]},\"manual_selection\":{\"active\":" + String(remaining ? "true" : "false") +
      ",\"remaining_seconds\":" + String((remaining + 999) / 1000) +
      ",\"id\":\"" + String(manualIdentity) + "\"},\"flight\":{";
  json += PsramBuffer("\"available\":") + String(shown.available ? "true" : "false") +
          ",\"emergency\":" + String(shown.emergency ? "true" : "false") +
          ",\"has_position\":" + String(shown.hasPosition ? "true" : "false") +
          ",\"on_ground\":" + String(shown.onGround ? "true" : "false") +
          ",\"hex\":\"" + jsonEscape(shown.hex) + "\"" +
          ",\"flight\":\"" + jsonEscape(shown.flight) + "\"" +
          ",\"squawk\":\"" + jsonEscape(shown.squawk) + "\"" +
          ",\"emergency_meaning\":\"" +
              jsonEscape(shown.emergency ? emergencyMeaning(shown.squawk) : "") + "\"" +
          ",\"emergency_count\":" + String(shown.emergencyCount) +
          ",\"emergency_index\":" + String(shown.emergencyIndex) +
          ",\"airline\":\"" + jsonEscape(shown.airline) + "\"" +
          ",\"aircraft_type\":\"" + jsonEscape(shown.type) + "\"" +
          ",\"aircraft_type_description\":\"" +
              jsonEscape(shown.typeDescription) + "\"" +
          ",\"special_type\":\"" + jsonEscape(shown.specialType) + "\"" +
          ",\"direction\":\"" +
              jsonEscape(localizedCompassToken(shown.direction)) + "\"" +
          ",\"vertical_motion\":\"" + jsonEscape(shown.verticalMotion) + "\"" +
          ",\"motion\":\"" + jsonEscape(shown.motion) + "\"" +
          ",\"selection_reason\":\"" +
              jsonEscape(shown.selectionReason) + "\"" +
          ",\"origin\":\"" + jsonEscape(shown.origin) + "\"" +
          ",\"destination\":\"" + jsonEscape(shown.destination) + "\"" +
          ",\"route_codes\":\"" + jsonEscape(shown.routeCodes) + "\"" +
          ",\"route_names\":\"" + jsonEscape(shown.routeNames) + "\"" +
          ",\"origin_name\":\"" + jsonEscape(shown.originName) + "\"" +
          ",\"destination_name\":\"" + jsonEscape(shown.destinationName) + "\"" +
          ",\"distance_km\":" + jsonNumberOrNull(shown.distanceKm) +
          ",\"altitude_ft\":" + jsonNumberOrNull(shown.altitudeFt, 0) +
          ",\"speed_kmh\":" + jsonNumberOrNull(shown.speedKmh, 0) +
          ",\"cpa_km\":" + jsonNumberOrNull(shown.cpaKm) +
          ",\"cpa_minutes\":" + jsonNumberOrNull(shown.cpaMinutes, 0) +
          ",\"cpa_seconds\":" +
              (cpaCountdownSeconds(shown) >= 0
                   ? String(cpaCountdownSeconds(shown)) : "null") +
          ",\"vertical_rate_fpm\":" +
              jsonNumberOrNull(shown.verticalRateFpm, 0) +
          ",\"bearing\":" + jsonNumberOrNull(shown.bearing, 0) +
          ",\"course_degrees\":" + jsonNumberOrNull(shown.courseDegrees,0) +
          ",\"course_compass\":\"" + TrackingNavigation::compass(shown.courseDegrees,uiEnglish) + "\"" +
          ",\"relative_bearing\":" +
              jsonNumberOrNull(shown.relativeBearing) + "}";
  json += ",\"weather\":";
  json += weatherDisplayJson();
  json += ",\"wind_warning\":";json += windWarningJson();
  json += ",\"flight_tracking\":";appendFlightTrackingJson(json);
  json += '}';
  webServer.sendHeader("Cache-Control", "no-store");
  sendPsramResponse("application/json; charset=utf-8", json);
}


PsramBuffer wifiScanDiagnosticJson();

#ifdef FLIGHTWALL_TIMING_DIAG
void handleMatrixTimingApi() {
  webServer.sendHeader("Cache-Control","no-store");
  if(!matrixTimingWebSnapshot.available()||!_PM_timingSnapshot(&matrixTimingWebSnapshot[0])){
    webServer.send(503,"application/json","{\"error\":\"Timing snapshot unavailable\"}");return;
  }
  PsramBuffer json;
  appendMatrixTimingJson(json,matrixTimingWebSnapshot[0],ESP.getCpuFreqMHz(),matrixRefreshHz,
      BRIGHTNESS_LEVELS[quietMatrixDimming()?0:brightnessIndex],FLIGHTWALL_MATRIX_HEIGHT);
  sendPsramResponse("application/json; charset=utf-8",json);
}
#endif

void handleStatusApi() {
  const RouteMemorySnapshot statusMemory = routeMemorySnapshot();
  FlightData statusFlight;
  String statusError;
  uint32_t statusUpdated = 0;
  if (xSemaphoreTake(flightMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    statusFlight = networkFlight;
    statusError = networkLastError;
    statusUpdated = networkLastSuccessfulPoll;
    xSemaphoreGive(flightMutex);
  }
  String statusWindDirection;
  float statusWindSpeed = NAN;
  float statusWindGust = NAN;
  float statusRain = NAN;
  if (xSemaphoreTake(weatherMutex, pdMS_TO_TICKS(50)) == pdTRUE) {
    if (isfinite(windDirectionDegrees))
      statusWindDirection = weatherCompassDirection(windDirectionDegrees);
    statusWindSpeed = windSpeedKph;
    statusWindGust = windGustKph;
    statusRain = rain24Mm;
    xSemaphoreGive(weatherMutex);
  }
  const float effectiveRadiusKm = statusFlight.emergency ? NAN :
                                  statusFlight.specialType.length()
                                      ? displayRadiusKm * 2.0f
                                      : displayRadiusKm;
  // End each append expression here: long operator+ chains retain all
  // temporaries until the final semicolon and exhaust the network task stack.
  PsramBuffer json;
  json.reserve(8192);
  json += PsramBuffer("{\"version\":\"");
  json += jsonEscape(APP_VERSION);
  json += "\",\"device_name\":\"";
  json += jsonEscape(DEVICE_NAME);
  json += "\",\"device_variant\":\"";
  json += jsonEscape(DEVICE_VARIANT);
  json += "\",\"matrix_available\":";
  json += String(FLIGHTWALL_HAS_MATRIX ? "true" : "false");
  json += ",\"status_led_available\":";
  json += String("true");
  json += ",\"status_led_brightness\":";
  json += String(statusLedBrightnessMode);
  json += ",\"status_led_state\":\"";
  json += jsonEscape(statusLedStateName(statusLedState()));
  json += "\"";
  json += ",\"ota_configured\":";
  json += String(otaPassword.length() >= 8 ? "true" : "false");
  json += ",\"language\":\"";
  json += String(uiEnglish ? "en" : "de");
  json += "\",\"build\":\"";
  json += jsonEscape(BUILD_TIMESTAMP);
  json += "\",\"uptime_seconds\":";
  json += String(millis() / 1000);
  json += ",\"free_heap\":";
  json += String(ESP.getFreeHeap());
  json += ",\"chip_temperature_c\":";
  json += jsonNumberOrNull(chipTemperatureC());
  json += ",\"bme280_available\":";
  json += String(environmentSensorAvailable ? "true" : "false");
#if FLIGHTWALL_HAS_MATRIX
  json += ",\"brightness_buttons_enabled\":";
  json += brightnessButtonsEnabled.load(std::memory_order_relaxed) ? "true" : "false";
  json += ",\"matrix_orientation\":\"";
  json += AutoMatrixOrientation::name(matrixOrientationMode.load());
  json += "\",\"matrix_auto_invert\":";
  json += matrixAutoInvert.load() ? "true" : "false";
  json += ",\"matrix_effective_rotation_180\":";
  json += matrixEffectiveRotation180.load() ? "true" : "false";
  json += ",\"orientation_sensor_available\":";
  json += orientationSensorAvailable.load() ? "true" : "false";
  json += ",\"orientation_sensor_address\":" + String(orientationSensorAddress.load());
  json += ",\"orientation_stable\":";
  json += orientationStable.load() ? "true" : "false";
  json += ",\"orientation_x_g\":" + jsonNumberOrNull(orientationX.load());
  json += ",\"orientation_y_g\":" + jsonNumberOrNull(orientationY.load());
  json += ",\"orientation_z_g\":" + jsonNumberOrNull(orientationZ.load());
  json += ",\"matrix_rotation_180\":";
  json += matrixRotation180.load(std::memory_order_relaxed) ? "true" : "false";
  json += ",\"christmas_pterosaur_enabled\":";
  json += christmasPterosaurEnabled.load(std::memory_order_relaxed) ? "true" : "false";
  const uint32_t board = airportBoardSetting.load(std::memory_order_relaxed);
  json += ",\"airport_board_enabled\":";
  json += (board & AirportBoard::Enabled) ? "true" : "false";
  json += ",\"airport_board_code\":\"" + airportBoardCode(board) + "\"";
  json += ",\"christmas_unicorn_enabled\":";
  json += christmasUnicornEnabled.load(std::memory_order_relaxed) ? "true" : "false";
  json += ",\"christmas_idle_enabled\":";
  json += christmasIdleEnabled.load(std::memory_order_relaxed) ? "true" : "false";
  json += ",\"matrix_rain_enabled\":";
  json += matrixRainEnabled.load(std::memory_order_relaxed) ? "true" : "false";
#endif
  json += ",\"environment_idle_display_enabled\":";
  json += String(environmentIdleDisplayEnabled ? "true" : "false");
  json += ",\"temperature_age_seconds\":";json += resolvedClimate.updated[0]?String((millis()-resolvedClimate.updated[0])/1000):String("null");
  json += ",\"humidity_age_seconds\":";json += resolvedClimate.updated[1]?String((millis()-resolvedClimate.updated[1])/1000):String("null");
  json += ",\"pressure_age_seconds\":";json += resolvedClimate.updated[2]?String((millis()-resolvedClimate.updated[2])/1000):String("null");
  json += ",\"dew_point_age_seconds\":";json += resolvedClimate.updated[3]?String((millis()-resolvedClimate.updated[3])/1000):String("null");
  json += ",\"temperature_source\":\"";json += WeatherFallback::name(resolvedClimate.sources[0]);json += "\"";
  json += ",\"humidity_source\":\"";json += WeatherFallback::name(resolvedClimate.sources[1]);json += "\"";
  json += ",\"pressure_source\":\"";json += WeatherFallback::name(resolvedClimate.sources[2]);json += "\"";
  json += ",\"dew_point_source\":\"";json += WeatherFallback::name(resolvedClimate.sources[3]);json += "\"";
  json += ",\"mold_risk_applicable\":";json += resolvedClimate.moldEligible && !outdoorClimateInUse.load(std::memory_order_relaxed)?"true":"false";
  json += ",\"mold_risk_reason\":\"";json += outdoorClimateInUse.load(std::memory_order_relaxed)?"outdoor_mqtt":resolvedClimate.moldEligible?"local_sensor":"missing_local_climate";json += "\"";
  json += ",\"mqtt_weather_elevation_m\":";json += jsonNumberOrNull(mqttWeatherElevationM);
  json += ",\"ambient_temperature_c\":";
  json += jsonNumberOrNull(ambientTemperatureC);
  json += ",\"relative_humidity_percent\":";
  json += jsonNumberOrNull(relativeHumidityPercent);
  json += ",\"dew_point_c\":";
  json += jsonNumberOrNull(dewPointC);
  json += ",\"mold_critical_surface_temperature_c\":";
  json += outdoorClimateInUse.load(std::memory_order_relaxed)?String("null"):jsonNumberOrNull(moldCriticalSurfaceTemperatureC);
  json += ",\"mold_risk\":\"";
  json += String(outdoorClimateInUse.load(std::memory_order_relaxed) ? "unavailable" : moldRiskLevel == MoldRiskLevel::High
          ? "high" : moldRiskLevel == MoldRiskLevel::Elevated
          ? "elevated" : moldRiskLevel == MoldRiskLevel::Normal
          ? "low" : "unavailable");
  json += "\"";
  json += ",\"elevated_humidity_duration_seconds\":";
  json += (elevatedHumiditySince
               ? String((millis() - elevatedHumiditySince) / 1000UL)
               : "0");
  json += ",\"station_pressure_hpa\":";
  json += jsonNumberOrNull(stationPressureHpa);
  json += ",\"air_pressure_hpa\":";
  json += jsonNumberOrNull(airPressureHpa);
  json += ",\"weather\":";
  json += weatherDisplayJson();
  json += ",\"wind_warning\":";json += windWarningJson();
  json += ",\"mqtt_weather_enabled\":";
  json += String(mqttWeatherEnabled ? "true" : "false");
  json += ",\"mqtt_connected\":";
  json += String(mqttConnected ? "true" : "false");
  json += ",\"mqtt_host\":\"";
  json += jsonEscape(mqttHost);
  json += "\"";
  json += ",\"mqtt_port\":";
  json += String(mqttPort);
  json += ",\"mqtt_last_message_age_seconds\":";
  json += (lastMqttMessage ? String((millis() - lastMqttMessage) / 1000) : "null");
  json += ",\"mqtt_error\":\"";
  json += jsonEscape(mqttLastError);
  json += "\"";
  json += ",\"wind_direction\":\"";
  json += jsonEscape(statusWindDirection);
  json += "\"";
  json += ",\"wind_speed_kph\":";
  json += jsonNumberOrNull(statusWindSpeed);
  json += ",\"wind_gust_kph\":";
  json += jsonNumberOrNull(statusWindGust);
  json += ",\"rain24_mm\":";
  json += jsonNumberOrNull(statusRain);
  json += ",\"wifi_ssid\":\"";
  json += jsonEscape(wifiSsid);
  json += "\"";
  json += ",\"wifi_connected_ssid\":\"";
  json += jsonEscape(WiFi.status() == WL_CONNECTED ? WiFi.SSID() : String(""));
  json += "\"";
  json += ",\"wifi_connected\":";
  json += String(WiFi.status() == WL_CONNECTED ? "true" : "false");
  json += ",\"hostname\":\"";
  json += String(DEVICE_HOSTNAME);
  json += ".local\"";
  json += ",\"local_ip\":\"";
  json += currentNetworkIpText();
  json += "\"";
  json += ",\"gateway_ip\":\"";
  json += (WiFi.status() == WL_CONNECTED ? WiFi.gatewayIP().toString() : "");
  json += "\"";
  json += ",\"subnet_mask\":\"";
  json += (WiFi.status() == WL_CONNECTED ? WiFi.subnetMask().toString() : "");
  json += "\"";
  json += ",\"dns_server\":\"";
  json += (WiFi.status() == WL_CONNECTED ? WiFi.dnsIP(0).toString() : "");
  json += "\"";
  json += ",\"wifi_channel\":";
  json += (WiFi.status() == WL_CONNECTED ? String(WiFi.channel()) : "null");
  json += ",\"mac_address\":\"";
  json += WiFi.macAddress();
  json += "\"";
  json += ",\"wifi_signal_quality\":\"";
  json += jsonEscape(wifiSignalQualityText());
  json += "\"";
  json += ",\"wifi_mode\":\"";
  json += wifiModeName();
  json += "\",\"wifi_ap_active\":";
  json += wifiAccessPointEnabled() ? "true" : "false";
  json += ",\"wifi_ap_ssid\":\"";
  json += wifiAccessPointEnabled() ? jsonEscape(WiFi.softAPSSID()) : String("");
  json += "\",\"wifi_ap_mac_address\":\"";
  json += WiFi.softAPmacAddress();
  json += "\",\"wifi_ap_ip\":\"";
  json += wifiAccessPointEnabled() ? WiFi.softAPIP().toString() : String("");
  json += "\"";
  json += ",\"wifi_scan\":";
  json += wifiScanDiagnosticJson();
  json += ",\"wifi_setup_ap_active\":";
  json += String(wifiSetupAccessPointActive ? "true" : "false");
  json += ",\"wifi_setup_ap_ssid\":\"";
  json += jsonEscape(wifiSetupAccessPointSsid);
  json += "\"";
  json += ",\"wifi_setup_ap_ip\":\"";
  json += (wifiSetupAccessPointActive ? WiFi.softAPIP().toString() : "");
  json += "\"";
  json += ",\"rssi\":";
  json += String(WiFi.RSSI());
  json += ",\"wifi_reconnects\":";
  json += String(wifiReconnectCount);
  json += ",\"wifi_transport_failure_cycles\":";
  json += String(networkRecovery.failures());
  json += ",\"wifi_transport_recoveries\":";
  json += String(networkRecovery.recoveries());
  json += ",\"last_wifi_transport_recovery_age_seconds\":";
  json += (networkRecovery.recoveries()
               ? String((millis() - networkRecovery.lastRecovery()) / 1000)
               : "null");
  json += ",\"webserver_starts\":";
  json += String(webServerStartCount);
  json += ",\"last_wifi_disconnect_age_seconds\":";
  json += (lastWifiDisconnect
               ? String((millis() - lastWifiDisconnect) / 1000)
               : "null");
  json += ",\"lux\":";
  json += (isnan(filteredLux) ? String("null") : String(filteredLux, 1));
  json += ",\"brightness_percent\":";
#if FLIGHTWALL_HAS_MATRIX
  json += String(BRIGHTNESS_LEVELS[quietMatrixDimming() ? 0 : brightnessIndex]);
#else
  json += String(BRIGHTNESS_LEVELS[brightnessIndex]);
#endif
  json += ",\"matrix_layout_width\":";
  json += String(matrixLayoutWidth());
  json += ",\"matrix_height\":";
  json += String(matrix.height());
  json += ",\"matrix_scan_rows\":";
  json += String(FLIGHTWALL_HAS_MATRIX ? matrix.height() / 2 : 0);
  json += ",\"matrix_bit_depth\":";
  json += String(BIT_DEPTH);
  json += ",\"matrix_refresh_hz\":";
  json += String(matrixRefreshHz);
#ifdef FLIGHTWALL_TIMING_DIAG
  json += ",\"matrix_timing_diagnostic\":true";
#endif
  json += ",\"matrix_show_count\":";
  json += String(matrixShowCount);
  json += ",\"matrix_show_last_us\":";
  json += String(matrixShowLastUs);
  json += ",\"matrix_show_max_us\":";
  json += String(matrixShowMaxUs);
  json += ",\"observer_elevation_m\":";
  json += String(observerElevationM, 0);
  json += ",\"far_elevation_angle_deg\":";
  json += String(farDirectionElevationDeg, 0);
  json += ",\"adsb_url\":\"";
  json += jsonEscape(activeAdsbUrl());
  json += "\"";
  json += ",\"adsb_url_1\":\"";
  json += jsonEscape(adsbUrl1);
  json += "\"";
  json += ",\"adsb_url_2\":\"";
  json += jsonEscape(adsbUrl2);
  json += "\"";
  json += ",\"adsb_url_3\":\"";
  json += jsonEscape(adsbFiUrl());
  json += "\"";
  json += ",\"adsb_source_name\":\"";
  json += jsonEscape(activeAdsbSourceName());
  json += "\"";
  json += ",\"active_adsb_source\":";
  json += String(activeAdsbSource + 1);
  json += ",\"current_adsb_source\":";
  json += String(currentAdsbSource + 1);
  json += ",\"adsb_failover_enabled\":";
  json += String(automaticAdsbFailover ? "true" : "false");
  json += ",\"adsb_failover_active\":";
  json += String(currentAdsbSource != activeAdsbSource ? "true" : "false");
  json += ",\"adsb_pacing\":";
  appendAdsbPacingJson(json);
  json += ",\"adsb_sources\":";
  appendAdsbSourceDiagnosticsJson(json);
  json += ",\"site_name\":\"";
  json += jsonEscape(siteName);
  json += "\"";
  json += ",\"site_latitude\":";
  json += String(siteLatitude, 6);
  json += ",\"site_longitude\":";
  json += String(siteLongitude, 6);
  json += ",\"view_heading\":";
  json += String(viewHeading, 0);
  json += ",\"route_prefetch_enabled\":";
  json += routesEnabled ? "true" : "false";
  json += ",\"route_prefetch_horizon_seconds\":180";
  json += ",\"route_prefetch_candidates\":";
  json += String(routePrefetchCandidates);
  json += ",\"route_prefetch_operations\":";
  json += String(routePrefetchOperations);
  json += ",\"display_radius_km\":";
  json += String(displayRadiusKm, 1);
#if FLIGHTWALL_HAS_MATRIX
  json += ",\"matrix_page_profile\":\"";
  json += matrixSimplePages.load(std::memory_order_relaxed) ? "simple" : "classic";
  json += "\"";
#endif
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  json += ",\"matrix_layout\":\"";
  json += LargeMatrixLayout::name(matrixLargeLayout.load(std::memory_order_relaxed));
  json += "\"";
  json += ",\"matrix_idle_radar\":\"";
  json += RadarIdle::name(matrixIdleRadar.load(std::memory_order_relaxed));
  json += "\"";
  json += ",\"matrix_radar_labels\":\"";
  json += IdleRadarLabels::layoutName(matrixRadarLabels.load(std::memory_order_relaxed));
  json += "\"";
#endif
  json += ",\"radar_sweep_style\":\"";
  json += RadarSweep::styleName(radarSweepLine.load(std::memory_order_relaxed));
  json += "\"";
  json += ",\"radar_sweep_duration_ms\":";
  json += String(radarSweepDurationMs.load(std::memory_order_relaxed));
  json += ",\"radar_sweep_interval_seconds\":";
  json += String(radarSweepIntervalSeconds);
  json += ",\"effective_radius_km\":";
  json += jsonNumberOrNull(effectiveRadiusKm);
  json += ",\"routes_enabled\":";
  json += String(routesEnabled ? "true" : "false");
  json += ",\"adsbdb_route_fallback_enabled\":";
  json += String(adsbDbFallbackEnabled ? "true" : "false");
  json += ",\"hide_sport_aircraft\":";
  json += String(hideSportAircraft ? "true" : "false");
  json += ",\"altitude_filter_enabled\":";
  json += String(altitudeFilterEnabled ? "true" : "false");
  json += ",\"maximum_altitude_ft\":";
  json += String(maximumAltitudeFt);
  json += ",\"received_aircraft\":";
  json += String(lastReceivedAircraft);
  json += ",\"candidate_aircraft\":";
  json += String(lastCandidateAircraft);
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32
  json += ",\"radar_idle_enabled\":";
  json += radarIdleEnabled.load(std::memory_order_relaxed) ? "true" : "false";
#endif
#if FLIGHTWALL_HAS_MATRIX
  json += ",\"radar_show_radius\":";
  json += radarShowRadius.load(std::memory_order_relaxed) ? "true" : "false";
#endif
  json += ",\"radar_hide_ground\":";
  json += radarHideGround.load(std::memory_order_relaxed) ? "true" : "false";
  json += ",\"radar_trails_enabled\":";
  json += String(radarTrailsEnabled ? "true" : "false");
  json += ",\"radar_trails_available\":";
  json += String(radarTrailStorage ? "true" : "false");
  json += ",\"radar_aircraft\":";
  json += String(networkRadarPointCount);
  json += ",\"last_adsb_attempt_age_seconds\":";
  json += (lastAdsbAttempt ? String((millis() - lastAdsbAttempt) / 1000) : "null");
  json += ",\"last_adsb_success_age_seconds\":";
  json += (lastAdsbSuccess ? String((millis() - lastAdsbSuccess) / 1000) : "null");
  json += ",\"display_update_age_seconds\":";
  json += (statusUpdated ? String((millis() - statusUpdated) / 1000) : "null");
  json += ",\"feed_timestamp\":";
  json += (lastFeedTimestamp ? String(lastFeedTimestamp) : "null");
  json += ",\"adsb_error\":\"";
  json += jsonEscape(lastAdsbError);
  json += "\"";
  json += ",\"display_error\":\"";
  json += jsonEscape(statusError);
  json += "\"";
  json += ",\"route_error\":\"";
  json += jsonEscape(lastRouteError);
  json += "\"";
  json += ",\"route_status\":\"";
  json += jsonEscape(currentRoute.status);
  json += "\"";
  json += ",\"route_source\":\"";
  json += jsonEscape(currentRoute.source);
  json += "\"";
  json += ",\"route_confidence\":";
  json += String(currentRoute.confidence);
  json += ",\"route_confidence_reason\":\"";
  json += jsonEscape(currentRoute.confidenceReason);
  json += "\"";
  json += ",\"route_cache_write_pending\":";
  json += String(routeClient.hasPendingWrites() ? "true" : "false");
  json += ",\"flight_available\":";
  json += String(statusFlight.available ? "true" : "false");
  json += ",\"emergency\":";
  json += String(statusFlight.emergency ? "true" : "false");
  json += ",\"has_position\":";
  json += String(statusFlight.hasPosition ? "true" : "false");
  json += ",\"hex\":\"";
  json += jsonEscape(statusFlight.hex);
  json += "\"";
  json += ",\"flight\":\"";
  json += jsonEscape(statusFlight.flight);
  json += "\"";
  json += ",\"on_ground\":";
  json += String(statusFlight.onGround ? "true" : "false");
  json += ",\"squawk\":\"";
  json += jsonEscape(statusFlight.squawk);
  json += "\"";
  json += ",\"emergency_meaning\":\"";
  json += jsonEscape(statusFlight.emergency ? emergencyMeaning(statusFlight.squawk) : "");
  json += "\"";
  json += ",\"emergency_count\":";
  json += String(statusFlight.emergencyCount);
  json += ",\"emergency_index\":";
  json += String(statusFlight.emergencyIndex);
  json += ",\"emergency_test_active\":";
  json += String(emergencyTestCount &&
                 static_cast<int32_t>(emergencyTestUntil - millis()) > 0
                     ? "true" : "false");
  json += ",\"airline\":\"";
  json += jsonEscape(statusFlight.airline);
  json += "\"";
  json += ",\"aircraft_type\":\"";
  json += jsonEscape(statusFlight.type);
  json += "\"";
  json += ",\"aircraft_type_description\":\"";
  json += jsonEscape(statusFlight.typeDescription);
  json += "\"";
  json += ",\"special_type\":\"";
  json += jsonEscape(statusFlight.specialType);
  json += "\"";
  json += ",\"origin\":\"";
  json += jsonEscape(statusFlight.origin);
  json += "\"";
  json += ",\"destination\":\"";
  json += jsonEscape(statusFlight.destination);
  json += "\"";
  json += ",\"route_codes\":\"";
  json += jsonEscape(statusFlight.routeCodes);
  json += "\"";
  json += ",\"route_names\":\"";
  json += jsonEscape(statusFlight.routeNames);
  json += "\"";
  json += ",\"distance_km\":";
  json += jsonNumberOrNull(statusFlight.distanceKm);
  json += ",\"altitude_ft\":";
  json += jsonNumberOrNull(statusFlight.altitudeFt, 0);
  json += ",\"speed_kmh\":";
  json += jsonNumberOrNull(statusFlight.speedKmh, 0);
  json += ",\"cpa_km\":";
  json += jsonNumberOrNull(statusFlight.cpaKm);
  json += ",\"cpa_minutes\":";
  json += jsonNumberOrNull(statusFlight.cpaMinutes, 0);
  json += ",\"cpa_seconds\":";
  json += (cpaCountdownSeconds(statusFlight) >= 0
               ? String(cpaCountdownSeconds(statusFlight)) : "null");
  json += ",\"vertical_rate_fpm\":";
  json += jsonNumberOrNull(statusFlight.verticalRateFpm, 0);
  json += ",\"vertical_motion\":\"";
  json += jsonEscape(statusFlight.verticalMotion);
  json += "\"";
  json += ",\"motion\":\"";
  json += jsonEscape(statusFlight.motion);
  json += "\"";
  json += ",\"selection_reason\":\"";
  json += jsonEscape(statusFlight.selectionReason);
  json += "\"";
  json += ",\"bearing\":";
  json += jsonNumberOrNull(statusFlight.bearing, 0);
  json += ",\"relative_bearing\":";
  json += jsonNumberOrNull(statusFlight.relativeBearing);
  json += ",\"daily_aircraft_statistics\":{\"unique_aircraft\":";
  json += String(seenAircraftCount);
  json += ",\"tracking_limit\":";
  json += String(OBSERVED_AIRCRAFT_TRACKING_LIMIT);
  json += ",\"tracking_limit_reached\":";
  json += String(aircraftTrackingLimitReached ? "true" : "false");
  json += ",\"period_started_epoch\":";
  json += (dailyStatisticsStarted
               ? String(static_cast<uint32_t>(dailyStatisticsStarted))
               : "null");
  json += "}";
  json += ",\"special_statistics\":{\"total\":";
  json += String(seenSpecialAircraftCount);
  json += ",\"tracking_limit\":";
  json += String(SPECIAL_AIRCRAFT_TRACKING_LIMIT);
  json += ",\"tracking_limit_reached\":";
  json += String(specialAircraftTrackingLimitReached ? "true" : "false");
  json += ",\"categories\":{\"transponder_7500\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::Emergency7500));
  json += ",\"transponder_7600\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::Emergency7600));
  json += ",\"transponder_7700\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::Emergency7700));
  json += ",\"german_airforce\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::GermanAirforce));
  json += ",\"military\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::Military));
  json += ",\"federal_police\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::FederalPolice));
  json += ",\"police\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::Police));
  json += ",\"government\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::Government));
  json += ",\"helicopter\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::Helicopter));
  json += ",\"airship\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::Airship));
  json += ",\"a380\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::A380));
  json += ",\"other\":";
  json += String(specialAircraftCount(SpecialStatisticCategory::Other));
  json += "}}";
  json += ",\"daily_journal\":{\"entries\":";
  json += String(dailyJournalCount);
  json += ",\"limit\":";
  json += String(DAILY_JOURNAL_LIMIT);
  json += ",\"limit_reached\":";
  json += String(dailyJournalLimitReached ? "true" : "false");
  json += "}";
  json += ",\"special_chronicle\":{\"entries\":";
  json += String(specialChronicleCount);
  json += ",\"limit\":";
  json += String(SPECIAL_CHRONICLE_LIMIT);
  json += ",\"limit_reached\":";
  json += String(specialChronicleLimitReached ? "true" : "false");
  json += "}";
  json += ",\"unknown_airports\":";
  json += unknownCodesJson(true);
  json += ",\"unknown_airlines\":";
  json += unknownCodesJson(false);
  json += ",\"unknown_code_limit\":";
  json += String(unknownCodeLimit);
  json += ",\"dropped_unknown_airports\":";
  json += String(droppedUnknownAirports());
  json += ",\"dropped_unknown_airlines\":";
  json += String(droppedUnknownAirlines());
  json += ",\"quiet_hours_enabled\":";
  json += String(quietHoursEnabled ? "true" : "false");
  json += ",\"quiet_hours_active\":";
  json += String(quietHoursAreActive() ? "true" : "false");
#if FLIGHTWALL_HAS_MATRIX
  json += ",\"aircraft_finder_enabled\":";
  json += aircraftFinderEnabled.load(std::memory_order_relaxed) ? "true" : "false";
  json += ",\"quiet_matrix_mode\":\"";
  json += quietMatrixDim.load(std::memory_order_relaxed) ? "dim" : "off";
  json += "\",\"quiet_matrix_dimming\":";
  json += quietMatrixDimming() ? "true" : "false";
#endif
  json += ",\"display_test\":";
  json += String(displayTestActive ? "true" : "false");
  json += ",\"crash_diagnostics\":";
  json += CrashDiagnostics::json(false);
  json += ",\"reset_reason\":\"";
  json += jsonEscape(resetReasonText());
  json += "\"";
  json += ",\"previous_watchdog_network_phase\":\"";
  json += jsonEscape(networkPhaseName(previousResetNetworkPhase));
  json += "\"";
  json += ",\"network_phase_max_ms\":{";
  json += "\"web\":";
  json += String(networkPhaseMaxMs[static_cast<size_t>(NetworkPhase::Web)]);
  json += ",\"ota\":";
  json += String(networkPhaseMaxMs[static_cast<size_t>(NetworkPhase::Ota)]);
  json += ",\"mqtt\":";
  json += String(networkPhaseMaxMs[static_cast<size_t>(NetworkPhase::Mqtt)]);
  json += ",\"wifi\":";
  json += String(networkPhaseMaxMs[static_cast<size_t>(NetworkPhase::Wifi)]);
  json += ",\"adsb\":";
  json += String(networkPhaseMaxMs[static_cast<size_t>(NetworkPhase::Adsb)]);
  json += ",\"route\":";
  json += String(networkPhaseMaxMs[static_cast<size_t>(NetworkPhase::Route)]);
  json += ",\"flash\":";
  json += String(networkPhaseMaxMs[static_cast<size_t>(NetworkPhase::Flash)]);
  json += "}}";
  json.remove(json.length() - 1);
  json += PsramBuffer(",\"lookup_overrides\":") + lookupStatusJson() + "}";
  json.remove(json.length() - 1);
  json += ",\"background_network\":{\"io_active\":";
  json += outboundIoActive ? "true" : "false";
  json += ",\"web_stack_free_bytes\":";
  json += webTaskHandle ? String(uxTaskGetStackHighWaterMark(webTaskHandle) * sizeof(StackType_t)) : "null";
  json += ",\"network_stack_free_bytes\":";
  json += networkTaskHandle ? String(uxTaskGetStackHighWaterMark(networkTaskHandle) * sizeof(StackType_t)) : "null";
  json += ",\"manual_test_pending\":";
  json += manualNetworkJob.queued || manualNetworkJob.running ? "true" : "false";
  json += ",\"mqtt_io_active\":";
  json += mqttIoActive ? "true" : "false";
  json += ",\"mqtt_stack_free_bytes\":";
  json += mqttTaskHandle ? String(uxTaskGetStackHighWaterMark(mqttTaskHandle) * sizeof(StackType_t)) : "null";
  json += "}}";
  json.remove(json.length()-1);
  json += ",\"mqtt_diagnostics\":";
  appendMqttReportJson(json,mqttRuntimeReport);
  json += '}';
  // Append without building a second full JSON document or large stack copy.
  json.remove(json.length() - 1);
  json += PsramBuffer(",\"radar_trails_storage_bytes\":") + String(radarTrailStorage ? sizeof(RadarTrailStorage) : 0) +
          ",\"free_psram_bytes\":" + String(ESP.getFreePsram());
  json += ",\"statistics_table_memory\":{\"storage\":\"psram\",\"ready\":";
  json += statisticsTablesReady() ? "true" : "false";
  json += ",\"allocated_bytes\":"; json += String(statisticsTableBytes());
  json += ",\"allocation_failures\":"; json += String(statisticsTableFailures());
  json += "}";
  json += ",\"flight_tracking\":";appendFlightTrackingJson(json);
  json += ",\"persistent_text_memory\":";
  appendPersistentTextMemoryJson(json);
  json += ",\"temporary_memory\":";
  appendTemporaryMemoryJson(json);
  json += ",\"route_memory\":";
  appendRouteMemoryJson(json, statusMemory);
  json += ",\"route_diagnostics\":{\"primary\":";
  appendRouteRequestJson(json, routeClient.diagnostics().primary);
  json += ",\"fallback\":";
  appendRouteRequestJson(json, routeClient.diagnostics().fallback);
  json += ",\"last_failure\":";
  appendRouteRequestJson(json, routeClient.diagnostics().lastFailure);
  json += "}}";
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader("Connection", "close");
  sendPsramResponse("application/json; charset=utf-8", json);
}


void handleUnknownCodesDownload() {
  PsramBuffer json;
  json.reserve(512);
  json = PsramBuffer("{\n  \"firmware_version\":\"") + jsonEscape(APP_VERSION) +
         "\",\n  \"uptime_seconds\":" + String(millis() / 1000UL) +
         ",\n  \"capacity_per_type\":" + String(unknownCodeLimit) +
         ",\n  \"unknown_airports\":" + unknownCodesJson(true) +
         ",\n  \"unknown_airlines\":" + unknownCodesJson(false) +
         ",\n  \"dropped_unknown_airports\":" +
         String(droppedUnknownAirports()) +
         ",\n  \"dropped_unknown_airlines\":" +
         String(droppedUnknownAirlines()) + "\n}\n";
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader(
      "Content-Disposition",
      "attachment; filename=\"flightwall-unknown-codes.json\"");
  webServer.sendHeader("Connection", "close");
  sendPsramResponse("application/json; charset=utf-8", json);
}


String csvEscape(String value) {
  value.replace("\"", "\"\"");
  value.replace("\r", " ");
  value.replace("\n", " ");
  return "\"" + value + "\"";
}


bool flushDownloadChunk(PsramBuffer &chunk) {
  if (chunk.failed()) { webServer.client().stop(); return false; }
  if (!chunk.length()) return true;
  webServer.sendContent(chunk.c_str(),chunk.length());
  chunk = "";
  return true;
}


void handleJournalJsonDownload() {
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader(
      "Content-Disposition",
      "attachment; filename=\"flightwall-daily-journal.json\"");
  webServer.setContentLength(CONTENT_LENGTH_UNKNOWN);
  webServer.send(200, "application/json; charset=utf-8", "");

  PsramBuffer chunk;
  chunk.reserve(4600);
  chunk = "{\n  \"firmware_version\":\"" + jsonEscape(APP_VERSION) +
          "\",\n  \"period_started\":\"" +
          jsonEscape(journalTimeText(dailyStatisticsStarted, true)) +
          "\",\n  \"entries_count\":" + String(dailyJournalCount) +
          ",\n  \"limit\":" + String(DAILY_JOURNAL_LIMIT) +
          ",\n  \"limit_reached\":" +
          String(dailyJournalLimitReached ? "true" : "false") +
          ",\n  \"entries\":[";
  for (size_t index = 0; index < dailyJournalCount; ++index) {
    const DailyJournalEntry &entry = dailyJournal[index];
    if (index) chunk += ',';
    chunk += "\n    {\"first_seen\":\"" +
             jsonEscape(journalTimeText(entry.firstSeen, true)) +
             "\",\"last_seen\":\"" +
             jsonEscape(journalTimeText(entry.lastSeen, true)) +
             "\",\"hex\":\"" + jsonEscape(entry.hex) +
             "\",\"flight\":\"" + jsonEscape(entry.flight) +
             "\",\"airline\":\"" + jsonEscape(entry.airline) +
             "\",\"type\":\"" + jsonEscape(entry.type) +
             "\",\"type_description\":\"" +
             jsonEscape(entry.typeDescription) +
             "\",\"route_codes\":\"" + jsonEscape(entry.routeCodes) +
             "\",\"route_names\":\"" + jsonEscape(entry.routeNames) +
             "\",\"classification\":\"" +
             jsonEscape(journalClassification(entry)) +
             "\",\"selection_reason\":\"" +
             jsonEscape(entry.selectionReason) +
             "\",\"squawk\":\"" + jsonEscape(entry.squawk) +
             "\",\"minimum_distance_km\":" +
             jsonNumberOrNull(entry.minimumDistanceKm) +
             ",\"minimum_cpa_km\":" + jsonNumberOrNull(entry.minimumCpaKm) +
             ",\"last_altitude_ft\":" +
             jsonNumberOrNull(entry.altitudeFt, 0) + "}";
    if (chunk.length() >= 4096 && !flushDownloadChunk(chunk)) return;
  }
  chunk += "\n  ]\n}\n";
  if (!flushDownloadChunk(chunk)) return;
  webServer.sendContent("");
}


void handleJournalCsvDownload() {
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader(
      "Content-Disposition",
      "attachment; filename=\"flightwall-daily-journal.csv\"");
  webServer.setContentLength(CONTENT_LENGTH_UNKNOWN);
  webServer.send(200, "text/csv; charset=utf-8", "");

  PsramBuffer chunk;
  chunk.reserve(4600);
  chunk = "First seen,Last seen,Hex,Flight,Airline,Type,Type description,Route codes,Route names,Classification,Selection reason,Squawk,Minimum distance km,Minimum CPA km,Last altitude ft\r\n";
  for (size_t index = 0; index < dailyJournalCount; ++index) {
    const DailyJournalEntry &entry = dailyJournal[index];
    chunk += csvEscape(journalTimeText(entry.firstSeen, true)) + ',' +
             csvEscape(journalTimeText(entry.lastSeen, true)) + ',' +
             csvEscape(entry.hex) + ',' + csvEscape(entry.flight) + ',' +
             csvEscape(entry.airline) + ',' + csvEscape(entry.type) + ',' +
             csvEscape(entry.typeDescription) + ',' +
             csvEscape(entry.routeCodes) + ',' +
             csvEscape(entry.routeNames) + ',' +
             csvEscape(journalClassification(entry)) + ',' +
             csvEscape(entry.selectionReason) + ',' +
             csvEscape(entry.squawk) + ',' +
             numberOrDash(entry.minimumDistanceKm) + ',' +
             numberOrDash(entry.minimumCpaKm) + ',' +
             numberOrDash(entry.altitudeFt, 0) + "\r\n";
    if (chunk.length() >= 4096 && !flushDownloadChunk(chunk)) return;
  }
  if (!flushDownloadChunk(chunk)) return;
  webServer.sendContent("");
}


void handleSpecialsJsonDownload() {
  PsramBuffer json;
  json.reserve(18000);
  json = PsramBuffer("{\n  \"firmware_version\":\"") + jsonEscape(APP_VERSION) +
         "\",\n  \"period_started\":\"" +
         jsonEscape(journalTimeText(dailyStatisticsStarted, true)) +
         "\",\n  \"entries_count\":" + String(specialChronicleCount) +
         ",\n  \"limit\":" + String(SPECIAL_CHRONICLE_LIMIT) +
         ",\n  \"limit_reached\":" +
         String(specialChronicleLimitReached ? "true" : "false") +
         ",\n  \"entries\":[";
  for (size_t index = 0; index < specialChronicleCount; ++index) {
    const SpecialChronicleEntry &entry = specialChronicle[index];
    if (index) json += ',';
    json += PsramBuffer("\n    {\"first_seen\":\"") +
            jsonEscape(journalTimeText(entry.firstSeen, true)) +
            "\",\"last_seen\":\"" +
            jsonEscape(journalTimeText(entry.lastSeen, true)) +
            "\",\"hex\":\"" + jsonEscape(entry.hex) +
            "\",\"flight\":\"" + jsonEscape(entry.flight) +
            "\",\"type\":\"" + jsonEscape(entry.type) +
            "\",\"type_description\":\"" +
            jsonEscape(entry.typeDescription) +
            "\",\"classification\":\"" + jsonEscape(entry.specialType) +
            "\",\"squawk\":\"" + jsonEscape(entry.squawk) +
            "\",\"route_codes\":\"" + jsonEscape(entry.routeCodes) +
            "\",\"displayed\":" + String(entry.displayed ? "true" : "false") +
            ",\"selection_reason\":\"" +
            jsonEscape(entry.selectionReason) +
            "\",\"minimum_distance_km\":" +
            jsonNumberOrNull(entry.minimumDistanceKm) +
            ",\"minimum_cpa_km\":" + jsonNumberOrNull(entry.minimumCpaKm) +
            "}";
  }
  json += "\n  ]\n}\n";
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader(
      "Content-Disposition",
      "attachment; filename=\"flightwall-special-chronicle.json\"");
  webServer.sendHeader("Connection", "close");
  sendPsramResponse("application/json; charset=utf-8", json);
}


void handleSpecialsCsvDownload() {
  String csv;
  csv.reserve(14000);
  csv = "First seen,Last seen,Hex,Flight,Type,Type description,Classification,Squawk,Route codes,Displayed,Selection reason,Minimum distance km,Minimum CPA km\r\n";
  for (size_t index = 0; index < specialChronicleCount; ++index) {
    const SpecialChronicleEntry &entry = specialChronicle[index];
    csv += csvEscape(journalTimeText(entry.firstSeen, true)) + ',' +
           csvEscape(journalTimeText(entry.lastSeen, true)) + ',' +
           csvEscape(entry.hex) + ',' + csvEscape(entry.flight) + ',' +
           csvEscape(entry.type) + ',' + csvEscape(entry.typeDescription) + ',' +
           csvEscape(entry.specialType) + ',' + csvEscape(entry.squawk) + ',' +
           csvEscape(entry.routeCodes) + ',' +
           csvEscape(entry.displayed ? "yes" : "no") + ',' +
           csvEscape(entry.selectionReason) + ',' +
           numberOrDash(entry.minimumDistanceKm) + ',' +
           numberOrDash(entry.minimumCpaKm) + "\r\n";
  }
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader(
      "Content-Disposition",
      "attachment; filename=\"flightwall-special-chronicle.csv\"");
  webServer.sendHeader("Connection", "close");
  sendPsramResponse("text/csv; charset=utf-8", csv);
}


const char *wifiSecurityName(wifi_auth_mode_t mode) {
  switch (mode) {
    case WIFI_AUTH_OPEN: return "OPEN";
    case WIFI_AUTH_WEP: return "WEP";
    case WIFI_AUTH_WPA_PSK: return "WPA";
    case WIFI_AUTH_WPA2_PSK: return "WPA2";
    case WIFI_AUTH_WPA_WPA2_PSK: return "WPA/WPA2";
    case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2 Enterprise";
    case WIFI_AUTH_WPA3_PSK: return "WPA3";
    case WIFI_AUTH_WPA2_WPA3_PSK: return "WPA2/WPA3";
    default: return "SECURED";
  }
}


PsramBuffer wifiScanDiagnosticJson() {
  PsramBuffer json("{\"state\":\"");
  json += wifiSurvey.stateName();
  json += "\",\"phase\":\"";
  json += wifiSurvey.phase;
  json += "\",\"error_name\":\"";
  json += esp_err_to_name(wifiSurvey.error);
  json += "\",\"error_code\":";
  json += String(wifiSurvey.error);
  json += ",\"scan_done_status\":";
  json += wifiSurvey.eventStatus.load() == UINT32_MAX ? String("null") : String(wifiSurvey.eventStatus.load());
  json += ",\"attempts\":";
  json += String(wifiSurvey.attempts);
  json += ",\"duration_ms\":";
  json += String(wifiSurvey.busy() ? millis() - wifiSurvey.started : wifiSurvey.duration);
  json += ",\"wifi_mode\":\"";
  json += wifiModeName();
  json += "\",\"ap_clients\":";
  json += String(WiFi.softAPgetStationNum());
  json += ",\"networks\":[]}";
  return json;
}


void handleWifiScanStart() {
  if (otaPreparing || otaInProgress) {
    webServer.send(409, "application/json; charset=utf-8",
                   "{\"state\":\"blocked\",\"message\":\"OTA läuft\"}");
    return;
  }
  if (!wifiSurvey.busy()) {
    WiFi.scanDelete();
    wifiScanResultJson = "";
    wifiScanRequested = true;
    wifiSurvey.request();
  }
  webServer.send(202, "application/json; charset=utf-8",
                 "{\"state\":\"running\"}");
}


void handleWifiScanResult() {
  if (!wifiScanRequested) {
    if (wifiScanResultJson.length()) {
      webServer.sendHeader("Cache-Control", "no-store");
      sendPsramResponse("application/json; charset=utf-8", wifiScanResultJson);
    } else {
      webServer.send(200, "application/json; charset=utf-8",
                     "{\"state\":\"idle\",\"networks\":[]}");
    }
    return;
  }

  if (wifiSurvey.busy()) {
    webServer.send(202, "application/json; charset=utf-8",
                   "{\"state\":\"running\"}");
    return;
  }
  if (wifiSurvey.state == WifiSurvey::State::Failed) {
    PsramBuffer json = wifiScanDiagnosticJson();
    webServer.sendHeader("Cache-Control", "no-store");
    sendPsramResponse("application/json; charset=utf-8", json, 0, SIZE_MAX, 500);
    return;
  }
  const int count = wifiSurvey.count;

  struct WifiScanEntry {
    String ssid;
    int32_t rssi;
    wifi_auth_mode_t security;
  };
  std::vector<WifiScanEntry> networks;
  networks.reserve(min(count, 32));
  for (int i = 0; i < count; ++i) {
    const String ssid = WiFi.SSID(i);
    if (!ssid.length()) continue;
    const int32_t rssi = WiFi.RSSI(i);
    bool merged = false;
    for (WifiScanEntry &entry : networks) {
      if (entry.ssid == ssid) {
        if (rssi > entry.rssi) {
          entry.rssi = rssi;
          entry.security = WiFi.encryptionType(i);
        }
        merged = true;
        break;
      }
    }
    if (!merged && networks.size() < 32) {
      networks.push_back({ssid, rssi, WiFi.encryptionType(i)});
    }
  }
  for (size_t i = 0; i < networks.size(); ++i) {
    for (size_t j = i + 1; j < networks.size(); ++j) {
      if (networks[j].rssi > networks[i].rssi) {
        const WifiScanEntry temporary = networks[i];
        networks[i] = networks[j];
        networks[j] = temporary;
      }
    }
  }

  PsramBuffer json = PsramBuffer("{\"state\":\"ready\",\"networks\":[");
  json.reserve(256 + networks.size() * 80);
  for (size_t i = 0; i < networks.size(); ++i) {
    if (i) json += ',';
    json += PsramBuffer("{\"ssid\":\"") + jsonEscape(networks[i].ssid) +
            "\",\"rssi\":" + String(networks[i].rssi) +
            ",\"security\":\"" + wifiSecurityName(networks[i].security) +
            "\",\"open\":" +
            String(networks[i].security == WIFI_AUTH_OPEN ? "true" : "false") +
            ",\"current\":" +
            String(WiFi.status() == WL_CONNECTED &&
                           networks[i].ssid == WiFi.SSID()
                       ? "true" : "false") + "}";
  }
  json += "]}";
  WiFi.scanDelete();
  wifiScanRequested = false;
  wifiScanResultJson = std::move(json);
  webServer.sendHeader("Cache-Control", "no-store");
  sendPsramResponse("application/json; charset=utf-8", wifiScanResultJson);
}


void handleRestart() {
  webServer.send(200, "text/html; charset=utf-8",
      String("<!doctype html><html lang='") + (uiEnglish ? "en" : "de") +
      "'><meta name='viewport' content='width=device-width'>"
      "<body style='font:18px system-ui;max-width:600px;margin:40px auto'>"
      "<h1>" + uiText("Neustart", "Restart") + "</h1><p>" +
      uiText("Der ESP wird neu gestartet.", "The ESP is restarting.") + "</p></body></html>");
  manualRebootAt = millis() + 750;
}


void handleDisplayTest() {
  if (displayTestActive || displayTestCommand == 1) displayTestCommand = 2;
  else displayTestCommand = 1;
  webServer.sendHeader("Location", "/config");
  webServer.send(303, "text/plain; charset=utf-8", uiText("Displaytest umgeschaltet", "Display test toggled"));
}


#if FLIGHTWALL_HAS_MATRIX
void handleChristmasPreview() {
  if (webServer.header("X-FlightWall-Config") != "1") {
    webServer.send(403, "text/plain", "Missing configuration request header");
    return;
  }
  const String figure = webServer.arg("figure");
  uint8_t id = 0;
  if (figure.length() >= 1 && figure.length() <= 2 && figure[0] != '0') {
    for (size_t i = 0; i < figure.length(); ++i) {
      if (figure[i] < '0' || figure[i] > '9') { id = 0; break; }
      id = id * 10 + uint8_t(figure[i] - '0');
    }
  }
  if (!id || id >= uint8_t(ChristmasIdle::Figure::Count)) {
    webServer.send(400, "text/plain; charset=utf-8", uiText("Unbekannte Figur.", "Unknown figure."));
    return;
  }
  if (!christmasPreviewAllowed()) {
    webServer.send(409, "text/plain; charset=utf-8",
        uiText("Matrix gerade gesperrt oder ausgeschaltet.", "Matrix is currently busy or switched off."));
    return;
  }
  christmasPreviewRequest.store(id);
  webServer.send(202, "text/plain; charset=utf-8",
      uiText("Vorschau gestartet.", "Preview started."));
}
#endif

bool otaAuthenticated() {
  if (otaPassword.length() < 8) {
    webServer.send(503, "text/plain; charset=utf-8", uiText("OTA ist nicht konfiguriert.", "OTA is not configured."));
    return false;
  }
  if (!webServer.authenticate("admin", otaPassword.c_str())) {
    webServer.requestAuthentication();
    return false;
  }
  return true;
}


namespace {
char* lookupUploadData = nullptr;
size_t lookupUploadBytes = 0;
bool lookupUploadComplete = false;
bool lookupUploadStarted = false;
String lookupUploadError;
void discardLookupUpload() {
  releaseLookupUpload(lookupUploadData); lookupUploadData = nullptr;
  lookupUploadBytes = 0; lookupUploadComplete = false; lookupUploadStarted = false;
}
bool lookupWriteAuthorized() {
  return otaPassword.length() >= 8 &&
      webServer.header("X-FlightWall-Lookup") == "1" &&
      webServer.authenticate("admin", otaPassword.c_str());
}
struct LookupFlashGuard {
  LookupFlashGuard() {
    settingsWritePreparing = true; delay(120);
    settingsWriteInProgress = true;
  }
  ~LookupFlashGuard() { settingsWriteInProgress = false; settingsWritePreparing = false; }
};
}

void handleLookupPage() {
  if (!otaAuthenticated()) return;
  PsramBuffer html = PsramBuffer("<!doctype html><html lang='") + String(uiEnglish ? "en" : "de") +
      "'><meta name='viewport' content='width=device-width'><title>Lookup</title>"
      "<style>body{font:16px system-ui;max-width:720px;margin:30px auto;padding:16px}button,input{margin:8px 0;padding:9px}pre{white-space:pre-wrap;overflow-wrap:anywhere}</style><body><h1>Lookup " +
      String(uiText("Ergänzungen", "extensions")) + "</h1><p>" +
      uiText("Eine Datei ersetzt alle bisherigen Ergänzungen. Eingebaute Tabellen bleiben erhalten. Kein Neustart nötig.",
             "One file replaces all previous extensions. Built-in tables remain available. No restart required.") + "</p><p>" +
      uiText("Version", "Version") + ": " + htmlEscape(lookupDataVersion()) +
      " · Airports: " + String(lookupAirportCount()) + " · Airlines: " +
      String(lookupAirlineCount()) + "</p><p>" + htmlEscape(lookupLastError()) + "</p>";
  if (!lookupStorageReady()) {
    html += "<button id='initialize' type='button'>" + String(uiText("Lookup-Speicher einrichten", "Initialize lookup storage")) + "</button><p>" +
        uiText("Nur bei der ersten Verwendung: richtet den gemeinsamen Dateispeicher ein. Ist er nicht lesbar, werden Lookup- und Profildateien auf dieser Partition gelöscht. Geräteeinstellungen bleiben erhalten.",
               "First use only: initializes shared file storage. If unreadable, lookup and settings-profile files on this partition are erased. Device settings are preserved.") + "</p>";
  }
  html += "<p><a href='/lookups-example.json'>" + String(uiText("Beispieldatei", "Example file")) +
      "</a> · <a href='/lookups.json'>" + uiText("Aktuelle Ergänzungen herunterladen", "Download current extensions") +
      "</a></p><form id='lookupForm'><input id='lookupFile' type='file' accept='.json,application/json' required><br><button>" +
      uiText("Prüfen und übernehmen", "Validate and apply") + "</button></form><p>" +
      uiText("Maximal 64 KiB, jeweils 256 Airports und Airlines. Flughäfen benötigen Namen und Koordinaten. Namen: Airports 28, Airlines 64 Zeichen.",
             "Maximum 64 KiB, 256 airports and 256 airlines. Airports require names and coordinates. Names: airports 28, airlines 64 characters.") +
      "</p><pre id='lookupResult'></pre><p><a href='/config'>" + uiText("Zurück", "Back") + "</a></p>";
  html += R"HTML(<script>
const result=document.getElementById('lookupResult');
document.getElementById('lookupForm').addEventListener('submit',async e=>{
 e.preventDefault();const f=document.getElementById('lookupFile').files[0];
 if(!f||f.size<1||f.size>65536){result.textContent='File size must be 1–65536 bytes';return}
 const data=new FormData();data.append('lookup',f);result.textContent='…';
 try{const r=await fetch('/lookups/upload',{method:'POST',headers:{'X-FlightWall-Lookup':'1'},body:data});result.textContent=await r.text();if(r.ok)setTimeout(()=>location.reload(),1800)}catch(e){result.textContent='Upload failed; check status before retrying'}
});
const initialize=document.getElementById('initialize');if(initialize)initialize.onclick=async()=>{
 if(!confirm('Lookup-Dateispeicher einrichten und formatieren? / Initialize and format lookup file storage?'))return;
 try{const r=await fetch('/lookups/initialize',{method:'POST',headers:{'X-FlightWall-Lookup':'1'}});result.textContent=await r.text();if(r.ok)location.reload()}catch(e){result.textContent='Initialization failed'}
};
</script></body></html>)HTML";
  webServer.sendHeader("Cache-Control", "no-store");
  sendPsramResponse("text/html; charset=utf-8", html);
}

void handleLookupUpload() {
  if (!lookupWriteAuthorized()) return;
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    noteWebMutation();
    if (lookupUploadStarted) {
      lookupUploadError = "Only one lookup file per request"; return;
    }
    lookupUploadStarted = true;
    lookupUploadError = ""; lookupUploadBytes = 0;
    if (upload.name != "lookup") { lookupUploadError = "Expected lookup file"; return; }
    lookupUploadData = static_cast<char*>(allocateLookupUpload());
    if (!lookupUploadData) lookupUploadError = "Insufficient PSRAM";
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (!lookupUploadData || !lookupUploadError.isEmpty()) return;
    if (upload.currentSize > lookupUploadLimit - lookupUploadBytes) {
      lookupUploadError = "Lookup file exceeds 65536 bytes"; return;
    }
    memcpy(lookupUploadData + lookupUploadBytes, upload.buf, upload.currentSize);
    lookupUploadBytes += upload.currentSize;
  } else if (upload.status == UPLOAD_FILE_END) {
    lookupUploadComplete = true;
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    discardLookupUpload(); lookupUploadError = "Upload aborted";
  }
}
void finishLookupUpload() {
  if (!otaAuthenticated()) { discardLookupUpload(); return; }
  if (!lookupWriteAuthorized()) {
    discardLookupUpload(); webServer.send(403, "text/plain", "Lookup request header required"); return;
  }
  bool installed = false;
  if (lookupUploadData && lookupUploadComplete && lookupUploadBytes && lookupUploadError.isEmpty()) {
    LookupFlashGuard guard;
    NetworkPhaseScope phase(NetworkPhase::Flash);
    installed = installLookupOverrides(lookupUploadData, lookupUploadBytes);
    if (!installed) lookupUploadError = lookupLastError();
  } else if (lookupUploadError.isEmpty()) lookupUploadError = "Incomplete lookup upload";
  discardLookupUpload();
  if (installed) {
    forgetResolvedUnknownCodes();
    routedFlight = ""; // Refresh current names through the existing route cache.
  }
  webServer.send(installed ? 200 : 400, "text/plain; charset=utf-8", installed
      ? uiText("Lookup-Ergänzungen übernommen. Kein Neustart erforderlich.", "Lookup extensions applied. No restart required.")
      : lookupUploadError);
  lookupUploadError = "";
}
void handleLookupInitialize() {
  if (!otaAuthenticated()) return;
  if (!lookupWriteAuthorized()) { webServer.send(403, "text/plain", "Lookup request header required"); return; }
  LookupFlashGuard guard;
  NetworkPhaseScope phase(NetworkPhase::Flash);
  const bool ok = initializeLookupStorage();
  if (ok) settingsProfilesStorageError = !SettingsProfileStorage::load(settingsProfiles());
  webServer.send(ok ? 200 : 503, "text/plain; charset=utf-8", ok
      ? "Lookup storage ready" : lookupLastError());
}
void handleLookupDownload() {
  if (!otaAuthenticated()) return;
  const size_t size = lookupStorageSize();
  if (!size) {
    webServer.send(200, "application/json", "{\"format\":\"flightwall-lookups-v1\",\"version\":\"empty\",\"airports\":[],\"airlines\":[]}"); return;
  }
  char* data = static_cast<char*>(allocateLookupUpload());
  if (!data || !lookupStorageRead(data, size)) {
    releaseLookupUpload(data); webServer.send(503, "text/plain", "Cannot read lookup file"); return;
  }
  webServer.sendHeader("Content-Disposition", "attachment; filename=flightwall-lookups.json");
  webServer.setContentLength(size);
  webServer.send(200, "application/json; charset=utf-8", "");
  webServer.sendContent(data, size);
  releaseLookupUpload(data);
}
void handleLookupExample() {
  webServer.sendHeader("Content-Disposition", "attachment; filename=flightwall-lookups-example.json");
  webServer.send(200, "application/json; charset=utf-8", R"JSON({
  "format": "flightwall-lookups-v1",
  "version": "example-1",
  "airports": [{"code":"DUS","name":"Düsseldorf","latitude":51.2895,"longitude":6.76678,"elevation_ft":147}],
  "airlines": [{"code":"DLH","name":"Lufthansa"}]
})JSON");
}

void handleOtaPage() {
  if (!otaAuthenticated()) return;
  String html = R"HTML(<!doctype html><html lang="de"><meta name="viewport" content="width=device-width">
<title>Firmware-Update</title><style>body{font:16px system-ui;max-width:600px;margin:40px auto;padding:16px}progress{width:100%;height:24px}button{padding:10px}</style>
<body><h1>Firmware-Update</h1><p>Installierte Version: <b id="before">%VERSION%</b></p>
<p>Hardwarevariante: <b>%VARIANT%</b></p>
<p>Nur die zu dieser Hardwarevariante gehörende PlatformIO-Datei <b>firmware.bin</b> auswählen. Während des Updates die Stromversorgung nicht trennen.</p>
<form id="upload"><input id="file" type="file" name="firmware" accept=".bin" required> <button>Prüfen und installieren</button></form>
<p><progress id="progress" max="100" value="0"></progress> <span id="percent">0%</span></p><p id="result"></p>
<script>
const form=document.getElementById('upload'),file=document.getElementById('file'),result=document.getElementById('result');
form.addEventListener('submit',async e=>{e.preventDefault();const f=file.files[0];if(!f||!f.name.toLowerCase().endsWith('.bin')){result.textContent='Bitte eine .bin-Firmware auswählen.';return}
const head=new Uint8Array(await f.slice(0,1).arrayBuffer());if(head[0]!==0xE9){result.textContent='Ungültige ESP32-Firmware: Dateikopf fehlt.';return}
if(!confirm('Firmware '+f.name+' wirklich installieren?'))return;const x=new XMLHttpRequest();x.open('POST','/update');
x.upload.onprogress=e=>{if(e.lengthComputable){const p=Math.round(e.loaded/e.total*100);progress.value=p;percent.textContent=p+'%'}};
x.onerror=()=>result.textContent='Netzwerkfehler während des Uploads.';
x.onload=()=>{let r;try{r=JSON.parse(x.responseText)}catch(e){result.textContent='Ungültige Antwort des ESP.';return}result.textContent=r.message;if(r.ok)pollVersion()};
const data=new FormData();data.append('firmware',f);result.textContent='Upload läuft…';x.send(data)});
function pollVersion(){let tries=0;result.textContent+=' Warte auf Neustart…';const timer=setInterval(async()=>{if(++tries>30){clearInterval(timer);result.textContent+=' ESP nicht wieder erreichbar.';return}try{const r=await fetch('/api/status',{cache:'no-store'});if(r.ok){const s=await r.json();clearInterval(timer);result.textContent='Update abgeschlossen. Version vorher: %VERSION%, danach: '+s.version+' ('+s.build+').' }}catch(e){}},2000)}
</script><p><a href="/">Zurück</a></p></body></html>)HTML";
  html.replace("%VERSION%", APP_VERSION);
  html.replace("%VERSION%", APP_VERSION);
  html.replace("%VARIANT%", DEVICE_VARIANT);
  translateWebPageToEnglish(html);
  webServer.send(200, "text/html; charset=utf-8", html);
}


void handleOtaUpload() {
  if (otaPassword.length() < 8 ||
      !webServer.authenticate("admin", otaPassword.c_str())) return;
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    noteWebMutation();
    otaUploadValid = false;
    otaBytesWritten = 0;
    otaErrorMessage = "";
    String filename = upload.filename;
    filename.toLowerCase();
    if (!filename.endsWith(".bin")) {
      otaErrorMessage = "Nur .bin-Firmwaredateien sind erlaubt.";
      return;
    }
    otaPreparing = true;
    vTaskDelay(pdMS_TO_TICKS(900));
    otaPreparing = false;
    otaInProgress = true;
    vTaskDelay(pdMS_TO_TICKS(100));
    Serial.printf("Web OTA start: %s\r\n", upload.filename.c_str());
    otaUploadValid = Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH);
    if (!otaUploadValid) otaErrorMessage = "OTA-Partition konnte nicht geöffnet werden.";
  } else if (upload.status == UPLOAD_FILE_WRITE) {
    if (!otaUploadValid || Update.hasError()) return;
    if (otaBytesWritten == 0 &&
        (upload.currentSize == 0 || upload.buf[0] != 0xE9)) {
      otaUploadValid = false;
      otaErrorMessage = "Ungültige ESP32-Firmware: falscher Dateikopf.";
      Update.abort();
      return;
    }
    const size_t written = Update.write(upload.buf, upload.currentSize);
    otaBytesWritten += written;
    if (written != upload.currentSize) {
      otaUploadValid = false;
      otaErrorMessage = "Flash-Schreibfehler während des Updates.";
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (otaUploadValid && otaBytesWritten > 0 &&
        !Update.hasError() && Update.end(true)) {
      Serial.printf("Web OTA complete: %u bytes\r\n", upload.totalSize);
    } else if (!otaErrorMessage.length()) {
      otaUploadValid = false;
      otaErrorMessage = "Firmwareprüfung oder Abschluss des Updates fehlgeschlagen.";
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    otaPreparing = false;
    otaInProgress = false;
    otaUploadValid = false;
    otaErrorMessage = "Upload wurde abgebrochen.";
    Serial.println("Web OTA aborted");
  }
}


void finishOtaUpload() {
  if (!otaAuthenticated()) return;
  const bool success = otaUploadValid && !Update.hasError() && Update.isFinished();
  if (!success && !otaErrorMessage.length()) otaErrorMessage = "Update fehlgeschlagen.";
  const String message = success ?
      "Firmware geprüft und installiert. Der ESP startet neu." : otaErrorMessage;
  const String json = String("{\"ok\":") + (success ? "true" : "false") +
      ",\"message\":\"" + jsonEscape(message) +
      "\",\"version_before\":\"" + APP_VERSION + "\"}";
  webServer.send(success ? 200 : 500, "application/json; charset=utf-8", json);
  if (success) otaRebootAt = millis() + 1500;
  else {
    otaPreparing = false;
    otaInProgress = false;
  }
}


void startArduinoOta() {
  if (otaStarted || otaPassword.length() < 8) return;
  ArduinoOTA.setHostname(DEVICE_HOSTNAME);
  ArduinoOTA.setPassword(otaPassword.c_str());
  ArduinoOTA.onStart([]() {
    otaPreparing = true;
    vTaskDelay(pdMS_TO_TICKS(900));
    otaPreparing = false;
    otaInProgress = true;
    setStatusLed(LedStatus::Updating);
    vTaskDelay(pdMS_TO_TICKS(100));
    Serial.println("PlatformIO OTA start");
    setNetworkError("OTA UPDATE");
  });
  ArduinoOTA.onEnd([]() { Serial.println("PlatformIO OTA complete"); });
  ArduinoOTA.onError([](ota_error_t error) {
    otaPreparing = false;
    otaInProgress = false;
    statusLedErrorUntil = millis() + 10000;
    setStatusLed(LedStatus::Error);
    Serial.printf("PlatformIO OTA error: %u\r\n", error);
    setNetworkError("OTA FEHLER");
  });
  ArduinoOTA.begin();
  otaStarted = true;
  Serial.printf("PlatformIO OTA enabled for %s.local\r\n", DEVICE_HOSTNAME);
}


bool parseMqttNumber(const String &payload, float &value) {
  char *end = nullptr;
  const float parsed = strtof(payload.c_str(), &end);
  while (end && *end && isspace(static_cast<unsigned char>(*end))) ++end;
  if (end == payload.c_str() || (end && *end) || !isfinite(parsed)) return false;
  value = parsed;
  return true;
}


bool parseMqttCompassDirection(String value, float &degrees) {
  static const char *directions[] = {
      "N", "NNE", "NE", "ENE", "E", "ESE", "SE", "SSE",
      "S", "SSW", "SW", "WSW", "W", "WNW", "NW", "NNW"};
  value.trim();
  value.toUpperCase();
  // MQTT may provide either German (O/ONO/OSO) or international English
  // (E/ENE/ESE) compass tokens. Store one language-neutral angle and only
  // localize it when it is rendered.
  value.replace("O", "E");
  for (uint8_t index = 0; index < 16; ++index) {
    if (value == directions[index]) {
      degrees = index * 22.5f;
      return true;
    }
  }
  return false;
}


bool parseMqttWeatherValue(uint8_t index, const char *text, float &number) {
  String value(text);value.trim();
  if (index==0) {
    if (!parseMqttNumber(value,number) && !parseMqttCompassDirection(value,number)) return false;
    number=fmodf(number,360.0f);if(number<0)number+=360.0f;return true;
  }
  if(index>=4){
    return index<MQTT_TOPIC_COUNT && parseMqttNumber(value,number) && WeatherFallback::valid(index-4,number);
  }
  if (!parseMqttNumber(value,number) || number<0) return false;
  if(index==3)number*=10.0f;
  return isfinite(number);
}

MqttSettings storedMqttSettings() {
  MqttSettings settings;settings.host=mqttHost;settings.port=mqttPort;
  settings.user=mqttUser;settings.password=mqttPassword;
  settings.topics[0]=windDirectionTopic;settings.topics[1]=windSpeedTopic;
  settings.topics[2]=windGustTopic;settings.topics[3]=rainTopic;
  settings.topics[4]=mqttTemperatureTopic;settings.topics[5]=mqttHumidityTopic;
  settings.topics[6]=mqttPressureTopic;settings.topics[7]=mqttDewPointTopic;return settings;
}

MqttSession *createMqttSession() {
  void *memory=heap_caps_malloc(sizeof(MqttSession),MALLOC_CAP_SPIRAM|MALLOC_CAP_8BIT);
  return memory?new(memory)MqttSession(parseMqttWeatherValue):nullptr;
}

void publishMqttWeather(const MqttReport &report) {
  if (xSemaphoreTake(weatherMutex,pdMS_TO_TICKS(50))!=pdTRUE)return;
  if(windWarningResetRequested.exchange(false))windWarningState.reset();
  windWarningState.configure(windWarningEnabled.load(std::memory_order_relaxed),windWarningThreshold.load(std::memory_order_relaxed));
  if(report.liveGustSequence && report.liveGustSequence!=consumedWindGustSequence){
    consumedWindGustSequence=report.liveGustSequence;
    windWarningState.receive(report.liveGustKph,report.liveGustUpdated,millis());
  }
  windWarningDirectionValid=report.valid[0] && report.lastValid[0];
  float *values[]={&windDirectionDegrees,&windSpeedKph,&windGustKph,&rain24Mm};
  uint32_t *updated[]={&windDirectionUpdated,&windSpeedUpdated,&windGustUpdated,&rainUpdated};
  for(unsigned i=0;i<4;++i)if(report.valid[i]){
    *values[i]=report.values[i];*updated[i]=report.updated[i];
    if(!lastMqttMessage || static_cast<int32_t>(report.updated[i]-lastMqttMessage)>0)lastMqttMessage=report.updated[i];
  }
  for(unsigned i=0;i<4;++i)if(report.valid[i+4]){
    mqttClimate.values[i]=report.values[i+4];mqttClimate.updated[i]=report.updated[i+4];
    if(!lastMqttMessage || static_cast<int32_t>(report.updated[i+4]-lastMqttMessage)>0)lastMqttMessage=report.updated[i+4];
  }
  xSemaphoreGive(weatherMutex);
}

void renderMqttTestResult(const MqttSession *session, bool cancelled) {
  PsramBuffer page;
  page+="<!doctype html><html><meta name='viewport' content='width=device-width'><body style='font:17px system-ui;max-width:800px;margin:30px auto;padding:12px'><h1>MQTT-Test</h1>";
  if(!session || cancelled){
    page+=uiText("<p>Test abgebrochen: Einstellungen geändert, WLAN getrennt oder nicht genug PSRAM.</p>","<p>Test cancelled: settings changed, Wi-Fi disconnected or insufficient PSRAM.</p>");
    manualNetworkJob.status=502;
  }else{
    const auto &r=session->report;
    page+="<p>";appendRouteTestHtmlText(page,session->settings.host.c_str());page+=':';page+=String(session->settings.port);page+="</p><p>DNS: ";
    page+=r.dnsOk?"OK":uiText("Fehler","failed");page+=" / ";page+=String(r.dnsMs);page+=" ms · TCP: ";page+=r.tcpOk?"OK":uiText("Fehler","failed");page+=" / ";page+=String(r.tcpMs);
    page+=" ms · MQTT: ";appendRouteTestHtmlText(page,mqttStateText(r.code));page+=" / ";page+=String(r.connackMs);page+=" ms</p>";
    page+="<p>MQTT 3.1.1 / TCP · Client-ID: ";appendRouteTestHtmlText(page,r.clientId);page+="</p>";
    page+=uiText("<p>Getestete Werte werden nicht gespeichert. Passwort und Benutzer werden nicht ausgegeben. Keine Testnachrichten veröffentlicht.</p>","<p>Tested settings are not saved. Credentials are not displayed. No test messages are published.</p>");
    page+=uiText("<table><tr><th>Topic</th><th>SUBACK</th><th>Empfangen / gültig / ungültig</th></tr>","<table><tr><th>Topic</th><th>SUBACK</th><th>Received / valid / invalid</th></tr>");
    unsigned configured=0;
    for(unsigned i=0;i<MQTT_TOPIC_COUNT;++i)if(session->settings.topics[i].length()){
      ++configured;page+="<tr><td>";appendRouteTestHtmlText(page,session->settings.topics[i].c_str());page+="</td><td>";
      if(r.subscription[i]>=0 && r.subscription[i]<=2)page+="OK";
      else if(r.subscription[i]>=3)page+=uiText("abgelehnt","denied");
      else if(r.subscription[i]==-3)page+=uiText("Senden fehlgeschlagen","write failed");
      else page+=uiText("nicht bestätigt","not confirmed");
      page+="</td><td>";page+=String(r.received[i]);page+=" / ";page+=String(r.valid[i]);page+=" / ";page+=String(r.invalid[i]);page+="</td></tr>";
    }
    page+="</table>";
    bool badData=false;for(unsigned i=0;i<MQTT_TOPIC_COUNT;++i)if(r.received[i] && !r.lastValid[i])badData=true;
    bool ok=r.connected && session->subscriptionsReady();manualNetworkJob.status=ok && !badData?200:502;
    if(badData)page+=uiText("<p>MQTT-Nachrichten empfangen, aber mindestens ein letzter Wetterwert ist ungültig.</p>","<p>MQTT messages received, but at least one latest weather value is invalid.</p>");
    if(ok && !session->allDataValid())page+=uiText("<p>Verbindung/Abonnements OK; Datenempfang noch nicht für alle Topics bestätigt. Ohne Retained-Wert kann ein späterer Messwert erforderlich sein.</p>","<p>Connection/subscriptions OK; valid data has not arrived on every topic yet. Without retained values, the next update may arrive later.</p>");
    if(!configured)page+=uiText("<p>Keine Wetter-Topics konfiguriert; nur Verbindung geprüft.</p>","<p>No weather topics configured; connection tested only.</p>");
  }
  page+="<p><a href='/config'>";page+=uiText("Zurück","Back");page+="</a></p></body></html>";
  manualNetworkJob.page=std::move(page);manualNetworkJob.running=false;manualNetworkJob.done=true;
}

bool mqttNetworkReady() {
  return WiFi.status()==WL_CONNECTED && !otaPreparing && !otaInProgress && !otaRebootAt && !manualRebootAt;
}

void mqttTask(void *) {
  MqttSession *runtime=nullptr,*probe=nullptr;
  uint32_t loaded=UINT32_MAX,testStarted=0;
  bool testing=false;
  uint8_t mac[6];const uint64_t efuseMac=ESP.getEfuseMac();for(unsigned i=0;i<6;++i)mac[i]=(efuseMac>>(8*i))&255;char id[32],testId[32];mqttClientId(id,sizeof(id),mac,false);mqttClientId(testId,sizeof(testId),mac,true);
  for(;;){
    {
      ApplicationStateLock state;
      const uint32_t started=millis();
      const bool usable=mqttNetworkReady();
      windWarningSnapshot(); // Expire the hold timer even on headless/disconnected systems.
      if(!runtime && (mqttWeatherEnabled||windWarningEnabled.load(std::memory_order_relaxed)))runtime=createMqttSession();
      if(runtime && loaded!=mqttConfigRevision){
        {MqttIoScope io;runtime->close();}
        runtime->settings=storedMqttSettings();
        if(!mqttWeatherEnabled)for(unsigned i=0;i<MQTT_TOPIC_COUNT;++i)if(!WindWarning::topicRequired(false,i))runtime->settings.topics[i]="";
        loaded=mqttConfigRevision;lastMqttAttempt=0;
        if(xSemaphoreTake(weatherMutex,pdMS_TO_TICKS(20))==pdTRUE){mqttClimate={};windWarningDirectionValid=false;xSemaphoreGive(weatherMutex);}
      }
      if(!usable || !(mqttWeatherEnabled||windWarningEnabled.load(std::memory_order_relaxed))){
        if(runtime && runtime->report.connected){MqttIoScope io;runtime->close();}
        mqttConnected=false;mqttLastError=!(mqttWeatherEnabled||windWarningEnabled.load(std::memory_order_relaxed))?"MQTT deaktiviert":"WLAN/Update nicht bereit";
      }else if(runtime){
        const uint32_t revision=mqttConfigRevision;
        if(!runtime->report.connected){
          if(!lastMqttAttempt || millis()-lastMqttAttempt>=MQTT_RETRY_MS){
            lastMqttAttempt=millis();bool connected;
            {MqttIoScope io;connected=runtime->connect(id);}
            if(connected && revision==mqttConfigRevision)++mqttReconnectCount;
            Serial.printf("MQTT: %s (%d), DNS %lu ms / TCP %lu ms / CONNACK %lu ms\r\n",mqttStateText(runtime->report.code),runtime->report.code,(unsigned long)runtime->report.dnsMs,(unsigned long)runtime->report.tcpMs,(unsigned long)runtime->report.connackMs);
          }
        }else{MqttIoScope io;runtime->step();}
        if(revision==mqttConfigRevision && (mqttWeatherEnabled||windWarningEnabled.load(std::memory_order_relaxed)) && mqttNetworkReady()){
          mqttRuntimeReport=runtime->report;mqttConnected=runtime->report.connected;
          mqttLastError=mqttConnected?"":mqttStateText(runtime->report.code);
          if(mqttConnected){
            if(runtime->subscriptionsDenied())mqttLastError="MQTT-Abonnementsfehler";
            else if(!runtime->subscriptionsReady() && millis()-runtime->report.connectedAtMs>=8000)mqttLastError="MQTT-SUBACK fehlt";
            for(unsigned i=0;i<MQTT_TOPIC_COUNT;++i)if(runtime->report.received[i] && !runtime->report.lastValid[i])mqttLastError="MQTT-Wetterwert ungültig";
          }
          if(mqttConnected){networkRecovery.progress();publishMqttWeather(runtime->report);}
        }
      }else mqttLastError="MQTT: kein PSRAM";
      if(manualNetworkJob.queued && manualNetworkJob.kind==ManualJobKind::Mqtt){
        manualNetworkJob.queued=false;manualNetworkJob.running=true;
        if(!probe)probe=createMqttSession();
        if(!mqttNetworkReady() || !probe || mqttTestRevision!=applicationRevision){renderMqttTestResult(probe,true);}
        else{
          probe->settings=std::move(requestedMqttTest);bool connected;
          {MqttIoScope io;connected=probe->connect(testId);}
          testStarted=millis();testing=connected;
          if(!connected || mqttTestRevision!=applicationRevision){
            {MqttIoScope io;probe->close();}
            renderMqttTestResult(probe,mqttTestRevision!=applicationRevision);testing=false;
          }
        }
      }
      if(testing){
        {MqttIoScope io;probe->step();}
        bool cancelled=mqttTestRevision!=applicationRevision || !mqttNetworkReady();
        if(cancelled || !probe->report.connected || probe->subscriptionsDenied() ||
           (probe->subscriptionsReady() && probe->allDataValid()) || millis()-testStarted>=8000){
          const bool wasConnected=probe->report.connected;
          {MqttIoScope io;probe->close();}
          probe->report.connected=wasConnected;
          renderMqttTestResult(probe,cancelled || mqttTestRevision!=applicationRevision);testing=false;
        }
      }
      uint32_t elapsed=millis()-started;auto &maximum=networkPhaseMaxMs[static_cast<size_t>(NetworkPhase::Mqtt)];if(elapsed>maximum)maximum=elapsed;
    }
    vTaskDelay(pdMS_TO_TICKS(50));
  }
}


void startWebServer() {
  if (webServerStarted) return;
  if (!webServerConfigured) {
    const char* lookupHeaders[] = {"X-FlightWall-Lookup", "X-FlightWall-Profiles", "X-FlightWall-Config", "X-FlightWall-Tracking"};
    webServer.collectHeaders(lookupHeaders, 4);
    webServer.on("/lookups", HTTP_GET, handleLookupPage);
    webServer.on("/lookups/upload", HTTP_POST, finishLookupUpload, handleLookupUpload);
    webServer.on("/lookups/initialize", HTTP_POST, handleLookupInitialize);
    webServer.on("/lookups.json", HTTP_GET, handleLookupDownload);
    webServer.on("/lookups-example.json", HTTP_GET, handleLookupExample);
    webServer.on("/", HTTP_GET, []() {
      pulseWebActivity();
      webServer.sendHeader("Location",
                           wifiSetupAccessPointActive ? "/config" : "/status",
                           true);
      webServer.send(302, "text/plain; charset=utf-8", "FlightWall");
    });
#ifdef FLIGHTWALL_TIMING_DIAG
    webServer.on("/api/matrix-timing",HTTP_GET,handleMatrixTimingApi);
    webServer.on("/matrix-timing",HTTP_GET,[](){webServer.send_P(200,"text/html; charset=utf-8",matrixTimingPage);});
#endif
    webServer.on("/status", HTTP_GET, []() {
      pulseWebActivity();
      webServer.sendHeader("Cache-Control", "no-store");
      sendPsramResponse("text/html; charset=utf-8", webPage(false));
    });
    webServer.on("/config", HTTP_GET, []() {
      pulseWebActivity();
      webServer.sendHeader("Cache-Control", "no-store");
      sendPsramResponse("text/html; charset=utf-8", webPage(true, false));
    });
    webServer.on("/display", HTTP_GET, []() {
      pulseWebActivity();
      handleWebDisplay();
    });
    webServer.on("/api/flight-tracking", HTTP_GET, handleFlightTracking);
    webServer.on("/api/flight-tracking", HTTP_POST, handleFlightTracking);
    webServer.on("/api/display", HTTP_GET, handleDisplayApi);
    webServer.on("/api/site-airports", HTTP_GET, handleSiteAirports);
    webServer.on("/api/radar-selection", HTTP_POST, handleRadarSelection);
    webServer.on("/api/status", HTTP_GET, handleStatusApi);
    webServer.on("/diagnostics/crash.json", HTTP_GET, []() {
      if (!otaAuthenticated()) return;
      webServer.sendHeader("Cache-Control", "no-store");
      webServer.sendHeader("Content-Disposition", "attachment; filename=flightwall-crash.json");
      sendPsramResponse("application/json; charset=utf-8", CrashDiagnostics::json(true));
    });
    webServer.on("/api/status-fragment", HTTP_GET, handleStatusFragment);
    webServer.on("/api/wifi-scan", HTTP_POST, []() {
      pulseWebActivity(); handleWifiScanStart();
    });
    webServer.on("/api/wifi-scan", HTTP_GET, handleWifiScanResult);
    webServer.on("/unknown-codes.json", HTTP_GET, []() {
      pulseWebActivity(); handleUnknownCodesDownload();
    });
    webServer.on("/api/settings-profiles", HTTP_GET, [](){pulseWebActivity();handleSettingsProfiles(false);});
    webServer.on("/api/settings-profiles", HTTP_POST, [](){pulseWebActivity();handleSettingsProfiles(true);});
    webServer.on("/configuration.json", HTTP_GET, []() {
      pulseWebActivity(); handleConfigurationDownload();
    });
    webServer.on("/configuration/restore", HTTP_POST, []() {
      pulseWebActivity(); handleConfigurationRestore();
    });
    webServer.on("/journal.json", HTTP_GET, []() {
      pulseWebActivity(); handleJournalJsonDownload();
    });
    webServer.on("/journal.csv", HTTP_GET, []() {
      pulseWebActivity(); handleJournalCsvDownload();
    });
    webServer.on("/specials.json", HTTP_GET, []() {
      pulseWebActivity(); handleSpecialsJsonDownload();
    });
    webServer.on("/specials.csv", HTTP_GET, []() {
      pulseWebActivity(); handleSpecialsCsvDownload();
    });
    webServer.on("/save", HTTP_POST, []() {
      pulseWebActivity(); handleWebSave();
    });
    webServer.on("/test-adsb", HTTP_POST, []() {
      pulseWebActivity(); handleAdsbTest();
    });
    webServer.on("/test-route", HTTP_POST, []() {
      pulseWebActivity(); handleRouteTest();
    });
    webServer.on("/test-mqtt",HTTP_POST,[](){pulseWebActivity();handleMqttTest();});
    webServer.on("/request-result", HTTP_GET, []() {
      pulseWebActivity(); handleManualNetworkJobResult();
    });
    webServer.on("/route-cache/delete", HTTP_POST, []() {
      pulseWebActivity(); handleRouteCacheDelete();
    });
    webServer.on("/route-cache/refresh", HTTP_POST, []() {
      pulseWebActivity(); handleRouteCacheRefresh();
    });
    webServer.on("/route-cache/clear", HTTP_POST, []() {
      pulseWebActivity(); handleRouteCacheClear();
    });
    webServer.on("/test-emergency", HTTP_POST, []() {
      pulseWebActivity(); handleEmergencyTest();
    });
    webServer.on("/stop-emergency-test", HTTP_POST, []() {
      pulseWebActivity(); handleStopEmergencyTest();
    });
#if FLIGHTWALL_HAS_MATRIX
    webServer.on("/christmas-preview", HTTP_POST, handleChristmasPreview);
    webServer.on("/display-test", HTTP_POST, []() { pulseWebActivity(); handleDisplayTest(); });
#endif
    webServer.on("/restart", HTTP_POST, []() {
      pulseWebActivity(); handleRestart();
    });
    webServer.on("/update", HTTP_GET, []() {
      pulseWebActivity(); handleOtaPage();
    });
    webServer.on("/update", HTTP_POST, finishOtaUpload, handleOtaUpload);
    webServer.onNotFound([]() {
      pulseWebActivity();
      if (wifiSetupAccessPointActive) {
        webServer.sendHeader("Location", "http://192.168.4.1/", true);
        webServer.send(302, "text/plain; charset=utf-8", "FlightWall Setup");
      } else {
        webServer.send(404, "text/plain; charset=utf-8", "Nicht gefunden");
      }
    });
    webServerConfigured = true;
  }
  webServer.begin();
  if (WiFi.status() == WL_CONNECTED && MDNS.begin(DEVICE_HOSTNAME))
    MDNS.addService("http", "tcp", 80);
  webServerStarted = true;
  ++webServerStartCount;
  if (WiFi.status() == WL_CONNECTED) {
    startArduinoOta();
    Serial.printf("Web interface: http://%s.local\r\n", DEVICE_HOSTNAME);
  }
}


void startSetupAccessPoint() {
  if (wifiSetupAccessPointActive) return;
  if (!wifiSetupAccessPointSsid.length()) {
    const uint32_t suffix = static_cast<uint32_t>(ESP.getEfuseMac() & 0xFFFFFF);
    char suffixText[7];
    snprintf(suffixText, sizeof(suffixText), "%06X", suffix);
    wifiSetupAccessPointSsid = String(WIFI_SETUP_AP_PREFIX) + "-" + suffixText;
  }
  WiFi.mode(WIFI_AP_STA);
  if (!WiFi.softAP(wifiSetupAccessPointSsid.c_str(),
                   WIFI_SETUP_AP_PASSWORD)) {
    setNetworkError("SETUP-WLAN FEHLER");
    return;
  }
  wifiSetupAccessPointActive = true;
  setupDnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  setupDnsServer.start(53, "*", WiFi.softAPIP());
  startWebServer();
  setNetworkError("WLAN EINRICHTUNG");
  Serial.printf("Wi-Fi setup network: %s / http://%s\r\n",
                wifiSetupAccessPointSsid.c_str(),
                WiFi.softAPIP().toString().c_str());
}


void stopSetupAccessPoint() {
  if (!wifiSetupAccessPointActive && !wifiAccessPointEnabled()) return;
  setupDnsServer.stop();
  // Disable only AP: softAPdisconnect(false) clears its credentials but leaves
  // the AP radio enabled, which can expose the SDK's default ESP_xxxxxx SSID.
  if (!WiFi.enableAP(false)) {
    Serial.println("Wi-Fi setup network could not be disabled");
    return;
  }
  wifiSetupAccessPointActive = false;
  Serial.println("Wi-Fi setup network stopped");
}


void stopNetworkServices() {
  ++mqttConfigRevision;
  mqttConnected = false;
  if (otaStarted) {
    ArduinoOTA.end();
    otaStarted = false;
  }
  MDNS.end();
  if (webServerStarted) {
    webServer.stop();
    webServerStarted = false;
  }
  Serial.println("Network services stopped after Wi-Fi disconnect");
}


bool recoverStalledWiFi() {
  // A station can remain WL_CONNECTED while every transport connection fails.
  // Runtime reconnect only: keep credentials, caches and lookup files.
  const uint32_t now = millis();
  const bool busy = otaPreparing || otaInProgress || otaRebootAt ||
      manualRebootAt || routeCacheWritePreparing || wifiSurvey.busy();
  if (!networkRecovery.due(now, WiFi.status() == WL_CONNECTED, busy)) return false;
  Serial.printf("Wi-Fi recovery: %u failed ADS-B cycles over at least 90 seconds; reconnecting\r\n",
                static_cast<unsigned>(networkRecovery.failures()));
  networkRecovery.recovering(now);
  stopNetworkServices();
  wifiWasConnected = false;
  lastWifiDisconnect = now;
  setNetworkError("WLAN WIEDERVERBINDUNG");
  WiFi.disconnect(false, false);
  vTaskDelay(pdMS_TO_TICKS(100));
  lastWiFiAttempt = millis();
  {
    NetworkPhaseScope phase(NetworkPhase::Wifi);
    if (!connectWiFi(10000)) startSetupAccessPoint();
  }
  // Re-enter the normal connection transition to restart network services.
  return true;
}


void flushDeferredRouteCacheIfIdle() {
  if (!routeClient.hasPendingWrites() || routeCacheWritePreparing ||
      routeCacheWriteInProgress || settingsWritePreparing ||
      settingsWriteInProgress) return;
  bool aircraftActive = true;
  if (xSemaphoreTake(flightMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
    aircraftActive = networkFlight.available;
    xSemaphoreGive(flightMutex);
  }
  if (aircraftActive && !quietHoursAreActive()) return;

  routeCacheWritePreparing = true;
  vTaskDelay(pdMS_TO_TICKS(120));
  routeCacheWriteInProgress = true;
  routeClient.flushPendingWrites();
  routeCacheWriteInProgress = false;
  routeCacheWritePreparing = false;
  Serial.println("Deferred route cache written while display was blanked");
}


void flushDeferredButtonSettings() {
  if (!buttonSettingsWritePending || settingsWritePreparing ||
      settingsWriteInProgress || routeCacheWritePreparing ||
      routeCacheWriteInProgress) return;
  settingsWritePreparing = true;
  vTaskDelay(pdMS_TO_TICKS(120));
  settingsWritePreparing = false;
  settingsWriteInProgress = true;
  if (xSemaphoreTake(preferencesMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
    preferences.putBool("autoLight", automaticBrightnessEnabled);
    preferences.putUChar("brightness", manualBrightnessIndex);
    xSemaphoreGive(preferencesMutex);
    buttonSettingsWritePending = false;
  }
  settingsWriteInProgress = false;
}


void webTask(void *) {
  for (;;) {
    {
      ApplicationStateLock state;
      if (webServerStarted) {
        NetworkPhaseScope phase(NetworkPhase::Web);
        webServer.handleClient();
      }
      wifiSurvey.service();
      if (wifiSetupAccessPointActive) setupDnsServer.processNextRequest();
      // A pending UI/OTA restart must not wait for a remote request timeout.
      const uint32_t now = millis();
      if (otaRebootAt && static_cast<int32_t>(now - otaRebootAt) >= 0) ESP.restart();
      if (manualRebootAt && static_cast<int32_t>(now - manualRebootAt) >= 0) ESP.restart();
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void networkTask(void *) {
  {
    ApplicationStateLock state;
    lastWiFiAttempt = millis();
    bool initiallyConnected = false;
    {
      NetworkPhaseScope phase(NetworkPhase::Wifi);
      initiallyConnected = connectWiFi(20000);
    }
    if (initiallyConnected) {
      wifiWasConnected = true;
      startWebServer();
      fetchLocalFlight();
      lastPoll = millis() - (adsbPollDeferred?POLL_INTERVAL_MS-min(POLL_INTERVAL_MS,adsbDeferredMs):0);
    } else {
      startSetupAccessPoint();
    }
  }
  for (;;) {
    {
      ApplicationStateLock state;
      const uint32_t now = millis();
      serviceDailyAircraftStatistics();
      const bool wifiConnected = WiFi.status() == WL_CONNECTED;
      if (!wifiConnected) networkRecovery.progress();
      if (!wifiConnected && wifiWasConnected) {
        wifiWasConnected = false;
        lastWifiDisconnect = now;
        stopNetworkServices();
        setNetworkError("WLAN GETRENNT");
        startSetupAccessPoint();
      } else if (wifiConnected && !wifiWasConnected) {
        wifiWasConnected = true;
        networkRecovery.progress();
        ++wifiReconnectCount;
        if (wifiSetupAccessPointActive) {
          stopSetupAccessPoint();
          stopNetworkServices();
        }
        startWebServer();
        Serial.println("Network services restarted after Wi-Fi reconnect");
      }
      if (wifiConnected) {
        if (otaStarted) {
          NetworkPhaseScope phase(NetworkPhase::Ota);
          ArduinoOTA.handle();
        }
        vTaskDelay(pdMS_TO_TICKS(1));
      }
      if (recoverStalledWiFi()) continue;
      if (!wifiConnected && !wifiSurvey.busy() && now - lastWiFiAttempt >= WIFI_RETRY_MS) {
        lastWiFiAttempt = now;
        NetworkPhaseScope phase(NetworkPhase::Wifi);
        connectWiFi(10000);
      }
      if (manualAircraftSelection.expire(now)) pollRequested = true;
      if(flightTracker.expire(now))stopFlightTracking();
      if (wifiConnected && !otaPreparing && !otaInProgress && !otaRebootAt && !manualRebootAt) {
        if (manualNetworkJob.queued && manualNetworkJob.kind != ManualJobKind::Mqtt &&
            (!manualNetworkJob.running || uint32_t(now - manualNetworkJob.lastStepMs) >= 250U)) {
          manualNetworkJob.lastStepMs = now;
          runManualNetworkJob();
        }
        if(!manualNetworkJob.running)serviceFlightTracking();
        if ((!manualNetworkJob.running || manualNetworkJob.kind == ManualJobKind::Route) &&
            (pollRequested || now - lastPoll >= POLL_INTERVAL_MS)) {
          pollRequested = false;
          lastPoll = now;
          fetchLocalFlight();
          if(adsbPollDeferred)lastPoll=millis()-POLL_INTERVAL_MS+min(POLL_INTERVAL_MS,adsbDeferredMs);
        }
      }
      {
        NetworkPhaseScope phase(NetworkPhase::Flash);
        flushDeferredButtonSettings();
        flushDeferredRouteCacheIfIdle();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

void setup() {
  CrashDiagnostics::initialize(APP_VERSION, DEVICE_VARIANT);
  Serial.begin(115200);
  delay(250);
  setStatusLedBrightness(1);
  setStatusLed(LedStatus::Starting);
  updateStatusLed(false);
  initializeNetworkDiagnostics();
  // Arduino initializes board PSRAM before setup(). Allocate only external
  // memory, once, before Protomatter reserves internal DMA buffers.
  radarTrailStorage = allocateRadarTrailStorage([](size_t bytes) -> void * {
    return heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  });
  Serial.printf("Radar history: %s (%u bytes), PSRAM free: %u bytes\r\n",
      radarTrailStorage ? "external PSRAM" : "unavailable",
      static_cast<unsigned>(radarTrailStorage ? sizeof(RadarTrailStorage) : 0),
      ESP.getFreePsram());
  const bool statisticsReady = initializeStatisticsTables();
  Serial.printf("Statistics/journals: %s (%u PSRAM bytes), allocation failures: %u\r\n",
      statisticsReady ? "ready" : "UNAVAILABLE - collection disabled",
      static_cast<unsigned>(statisticsTableBytes()),
      static_cast<unsigned>(statisticsTableFailures()));
  trackedAircraft.allocate();
#ifdef FLIGHTWALL_TIMING_DIAG
  matrixTimingWebSnapshot.allocate();matrixTimingDisplaySnapshot.allocate();
#endif
  weatherTrendHistory.allocate();
  displayTaskHandle = xTaskGetCurrentTaskHandle();
  initializeLookupOverrides();
  applicationMutex = xSemaphoreCreateMutex();
  configureNetworkIo({releaseApplicationForIo, acquireApplicationAfterIo, applicationOperationCancelled});
  flightMutex = xSemaphoreCreateMutex();
  preferencesMutex = xSemaphoreCreateMutex();
  weatherMutex = xSemaphoreCreateMutex();
  if (applicationMutex == nullptr || flightMutex == nullptr || preferencesMutex == nullptr ||
      weatherMutex == nullptr) {
    Serial.println("Cannot create FreeRTOS mutexes");
    while (true) delay(1000);
  }
#if FLIGHTWALL_HAS_MATRIX
  const ProtomatterStatus status = matrix.begin();
  if (status != PROTOMATTER_OK) {
    Serial.printf("Protomatter error: %d\r\n", static_cast<int>(status));
    while (true) delay(1000);
  }
  pinMode(BUTTON_UP_PIN, INPUT_PULLUP);
  pinMode(BUTTON_DOWN_PIN, INPUT_PULLUP);
  attachInterrupt(
      digitalPinToInterrupt(BUTTON_UP_PIN), onButtonUpPressed, FALLING);
  attachInterrupt(
      digitalPinToInterrupt(BUTTON_DOWN_PIN), onButtonDownPressed, FALLING);
#else
  Serial.println("Headless ESP32-S3 mode: HUB75 output disabled");
  Serial.printf("Flash: %u bytes, PSRAM: %u bytes\r\n",
                ESP.getFlashChipSize(), ESP.getPsramSize());
#endif

  preferences.begin("flightwall", false);
  const uint8_t settingsVersion = preferences.getUChar("settingsVer", 1);
  wifiSsid = preferences.getString("wifiSsid", WIFI_SSID);
  wifiPassword = preferences.getString("wifiPass", WIFI_PASSWORD);
  otaPassword = preferences.getString("otaPass", OTA_PASSWORD);
  if (otaPassword.length() > 0 && otaPassword.length() < 8)
    otaPassword = "";
  if (otaPassword.length() > 63) otaPassword.remove(63);
  if (!wifiSsid.length() || wifiSsid.length() > 32) wifiSsid = WIFI_SSID;
  const uint32_t setupSuffix =
      static_cast<uint32_t>(ESP.getEfuseMac() & 0xFFFFFF);
  char setupSuffixText[7];
  snprintf(setupSuffixText, sizeof(setupSuffixText), "%06X", setupSuffix);
  wifiSetupAccessPointSsid =
      String(WIFI_SETUP_AP_PREFIX) + "-" + setupSuffixText;
  manualBrightnessIndex = preferences.getUChar("brightness", 1);
  if (settingsVersion < 2) {
    const uint8_t migratedLevels[] = {1, 3, 6};
    manualBrightnessIndex = manualBrightnessIndex < 3
        ? migratedLevels[manualBrightnessIndex] : 3;
    preferences.putUChar("brightness", manualBrightnessIndex);
    preferences.putUChar("settingsVer", 2);
  }
  if (settingsVersion < 11) {
    // Preserve the approximate brightness selected with the former seven
    // 3-bit levels when migrating to the three native 2-bit levels.
    if (manualBrightnessIndex <= 1) {
      manualBrightnessIndex = 0;
    } else if (manualBrightnessIndex <= 4) {
      manualBrightnessIndex = 1;
    } else {
      manualBrightnessIndex = 2;
    }
    preferences.putUChar("brightness", manualBrightnessIndex);
  }
  if (settingsVersion < 12) {
    // Restore the closest native 3-bit levels from the stable 2-bit firmware.
    const uint8_t migratedLevels[] = {1, 3, 6};
    manualBrightnessIndex = manualBrightnessIndex < 3
        ? migratedLevels[manualBrightnessIndex] : 3;
    preferences.putUChar("brightness", manualBrightnessIndex);
  }
  if (settingsVersion < 13) {
    preferences.putFloat("farAngle", DEFAULT_FAR_ELEVATION_DEG);
  }
  if (manualBrightnessIndex >= BRIGHTNESS_LEVEL_COUNT) manualBrightnessIndex = 1;
  brightnessIndex = manualBrightnessIndex;
#if FLIGHTWALL_HAS_MATRIX
  bootShowIp.store(preferences.getBool("bootIp", true), std::memory_order_relaxed);
  matrixRotation180.store(preferences.getBool("matrixRotate", false), std::memory_order_relaxed);
  const uint8_t savedOrientation = preferences.getUChar("orientMode", matrixRotation180.load() ? AutoMatrixOrientation::Rotated : AutoMatrixOrientation::Normal);
  matrixOrientationMode.store(savedOrientation <= AutoMatrixOrientation::Rotated ? savedOrientation : (matrixRotation180.load() ? AutoMatrixOrientation::Rotated : AutoMatrixOrientation::Normal));
  matrixAutoInvert.store(preferences.getBool("orientInvert", false));
  matrixEffectiveRotation180.store(matrixOrientationMode.load() == AutoMatrixOrientation::Auto ? matrixRotation180.load() : matrixOrientationMode.load() == AutoMatrixOrientation::Rotated);
  brightnessButtonsEnabled.store(preferences.getBool("brightButtons", true), std::memory_order_relaxed);
#endif
  matrixReducedWidth.store(preferences.getBool("matrixNarrow", false), std::memory_order_relaxed);
  automaticBrightnessEnabled = preferences.getBool("autoLight", true);
  displayEnabled = preferences.getBool("displayOn", true);
  uiEnglish = preferences.getBool("uiEnglish", false);
#if FLIGHTWALL_HAS_MATRIX
  environmentIdleDisplayEnabled = preferences.getBool("envIdle", true);
  matrixRainEnabled.store(preferences.getBool("matrixRain", false), std::memory_order_relaxed);
  airportBoardSetting.store(preferences.getUInt("airportBoard", AirportBoard::DefaultCode),
                            std::memory_order_relaxed);
  christmasIdleEnabled.store(preferences.getBool("xmasIdle", false), std::memory_order_relaxed);
  christmasPterosaurEnabled.store(preferences.getBool("xmasPtero", false), std::memory_order_relaxed);
  christmasUnicornEnabled.store(preferences.getBool("xmasUnicorn", false), std::memory_order_relaxed);
#else
  environmentIdleDisplayEnabled = false;
#endif
  const uint16_t storedWindConfig=preferences.getUShort("windWarnCfg",WindWarning::DefaultThreshold);
  windWarningEnabled.store((storedWindConfig&0x8000)!=0,std::memory_order_relaxed);
  const uint16_t storedWindThreshold=storedWindConfig&0x7fff;
  windWarningThreshold.store(WindWarning::validThreshold(storedWindThreshold)?storedWindThreshold:WindWarning::DefaultThreshold,std::memory_order_relaxed);
  mqttWeatherEnabled = preferences.getBool("mqttOn", true);
  mqttHost = preferences.getString("mqttHost", DEFAULT_MQTT_HOST);
  mqttPort = preferences.getUShort("mqttPort", DEFAULT_MQTT_PORT);
  mqttUser = preferences.getString("mqttUser", DEFAULT_MQTT_USER);
  mqttPassword = preferences.getString("mqttPass", MQTT_PASSWORD);
  windDirectionTopic = preferences.getString(
      "windDirTop", DEFAULT_WIND_DIRECTION_TOPIC);
  windSpeedTopic = preferences.getString(
      "windSpdTop", DEFAULT_WIND_SPEED_TOPIC);
  windGustTopic = preferences.getString(
      "windGstTop", DEFAULT_WIND_GUST_TOPIC);
  rainTopic = preferences.getString("rainTop", DEFAULT_RAIN_TOPIC);
  mqttTemperatureTopic=preferences.getString("mqttTempTop","zons/weather/outTemp_C");
  mqttHumidityTopic=preferences.getString("mqttHumTop","zons/weather/outHumidity");
  mqttPressureTopic=preferences.getString("mqttPresTop","zons/weather/pressure_mbar");
  mqttDewPointTopic=preferences.getString("mqttDewTop","zons/weather/dewpoint_C");
  mqttWeatherElevationM=preferences.getFloat("mqttElevM",40.0f);
  if(!isfinite(mqttWeatherElevationM)||mqttWeatherElevationM< -500||mqttWeatherElevationM>9000)mqttWeatherElevationM=40;
#if FLIGHTWALL_HAS_MATRIX
  aircraftFinderEnabled.store(preferences.getBool("aircraftFinder", false), std::memory_order_relaxed);
  quietMatrixDim.store(preferences.getBool("quietDim", false), std::memory_order_relaxed);
#endif
  quietHoursEnabled = preferences.getBool("quietOn", false);
  quietHoursStartMinutes = constrain(
      preferences.getUShort("quietStart", 23 * 60 + 55),
      static_cast<uint16_t>(0), static_cast<uint16_t>(1439));
  quietHoursEndMinutes = constrain(
      preferences.getUShort("quietEnd", 5 * 60 + 55),
      static_cast<uint16_t>(0), static_cast<uint16_t>(1439));
  statusLedBrightnessMode = constrain(
      preferences.getUChar("statusLed", 1), 0, 2);
  setStatusLedBrightness(statusLedBrightnessMode);
  displayRadiusKm = preferences.getFloat("radiusKm", DEFAULT_DISPLAY_RADIUS_KM);
  observerElevationM = constrain(
      preferences.getFloat("observerElevM", 0.0f), -500.0f, 9000.0f);
  farDirectionElevationDeg = constrain(
      preferences.getFloat("farAngle", DEFAULT_FAR_ELEVATION_DEG),
      10.0f, 45.0f);
  pageIntervalMs = preferences.getUInt("pageMs", DEFAULT_PAGE_INTERVAL_MS);
  lowLuxThreshold = preferences.getFloat("lowLux", 20.0f);
  highLuxThreshold = preferences.getFloat("highLux", 800.0f);
  adsbUrl1 = preferences.getString("adsbUrl", DEFAULT_ADSB_URL);
  adsbUrl2 = preferences.getString("adsbUrl2", "");
  activeAdsbSource = preferences.getUChar("adsbActive", 0);
  if (activeAdsbSource > 2 || (activeAdsbSource == 1 && !adsbUrl2.length()))
    activeAdsbSource = 0;
  automaticAdsbFailover = preferences.getBool("adsbFailover", true);
  currentAdsbSource = activeAdsbSource;
  routeUrl = preferences.getString("routeUrl", DEFAULT_ROUTE_URL);
  siteName = preferences.getString("siteName", "");
  if (!validSiteName(siteName.c_str(), siteName.length())) siteName = "";
  siteLatitude = preferences.getDouble("siteLat", DEFAULT_SITE_LATITUDE);
  siteLongitude = preferences.getDouble("siteLon", DEFAULT_SITE_LONGITUDE);
  viewHeading = preferences.getFloat("heading", DEFAULT_VIEW_HEADING);
  settingsProfilesStorageError = !SettingsProfileStorage::load(settingsProfiles());
  bool loadedProfiles = false;
  const size_t profileSize = preferences.getBytesLength("siteProfiles");
  if (profileSize && profileSize <= SiteProfiles::MaxBytes) {
    PsramBuffer stored;
    if (stored.reserve(profileSize) && preferences.getBytes("siteProfiles", stored.data(), profileSize) == profileSize)
      loadedProfiles = siteProfiles().decode(stored.c_str(), profileSize);
  }
  if (!loadedProfiles) siteProfiles().legacy(siteName, siteLatitude, siteLongitude, observerElevationM, viewHeading);
  applyActiveSiteProfile(siteProfiles().selected());
  routesEnabled = preferences.getBool("routesOn", true);
  adsbDbFallbackEnabled = preferences.getBool("routeFallback", true);
  radarTrailsEnabled = preferences.getBool("radarTrails", true);
  radarHideGround.store(preferences.getBool("radarHideGnd", false), std::memory_order_relaxed);
#if FLIGHTWALL_HAS_MATRIX
  matrixSimplePages.store(preferences.getBool("simplePages", false), std::memory_order_relaxed);
  radarShowRadius.store(preferences.getBool("radarRadius", true), std::memory_order_relaxed);
#endif
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 32
  radarIdleEnabled.store(preferences.getBool("radarIdle", true), std::memory_order_relaxed);
#endif
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  matrixLargeLayout.store(LargeMatrixLayout::valid(preferences.getUChar("largeLayout", LargeMatrixLayout::Full)), std::memory_order_relaxed);
  matrixIdleRadar.store(RadarIdle::valid(preferences.getUChar("idleRadar", RadarIdle::Lower)), std::memory_order_relaxed);
  matrixRadarLabels.store(preferences.getUChar("radarLabels", IdleRadarLabels::Footer) == IdleRadarLabels::Sidebar ? IdleRadarLabels::Sidebar : IdleRadarLabels::Footer, std::memory_order_relaxed);
#endif
  radarSweepLine.store(preferences.getBool("radarSweepLine", false), std::memory_order_relaxed);
  radarSweepDurationMs.store(RadarSweep::duration(preferences.getUShort("radarSweepMs", RadarSweep::PeriodMs)), std::memory_order_relaxed);
  hideSportAircraft = preferences.getBool("hideSport", true);
  altitudeFilterEnabled = preferences.getBool("altFilter", false);
  maximumAltitudeFt = preferences.getInt(
      "maxAltFt", DEFAULT_MAXIMUM_ALTITUDE_FT);
  customPageText = displayAscii(preferences.getString("customText", ""));
  customPageText.trim();
  if (customPageText.length() > 128) customPageText.remove(128);
  customScrollSpeed = preferences.getUChar("customSpd", 1);
  if (customScrollSpeed > 2) customScrollSpeed = 1;
  radarSweepIntervalSeconds = constrain(
      preferences.getUChar(
          "radarSweepSec", DEFAULT_RADAR_SWEEP_INTERVAL_SECONDS),
      static_cast<uint8_t>(0), static_cast<uint8_t>(10));
  smoothTransitions = preferences.getBool("smooth", true);
  for (uint8_t page = 0; page < PAGE_COUNT; ++page) {
    pageEnabled[page] = preferences.getBool(
        ("p" + String(page) + "On").c_str(), true);
    pageDurationMs[page] = preferences.getUInt(
        ("p" + String(page) + "Ms").c_str(), pageIntervalMs);
    pageOrder[page] = preferences.getUChar(
        ("order" + String(page)).c_str(), page);
  }
  if (settingsVersion < 15) preferences.putUChar("settingsVer", 15);
  displayRadiusKm = constrain(displayRadiusKm, 1.0f, 100.0f);
  siteLatitude = constrain(siteLatitude, -90.0, 90.0);
  siteLongitude = constrain(siteLongitude, -180.0, 180.0);
  viewHeading = constrain(viewHeading, 0.0f, 359.0f);
  maximumAltitudeFt = constrain(maximumAltitudeFt, 1000, 100000);
  pageIntervalMs = constrain(pageIntervalMs, 2000UL, 60000UL);
  bool validStoredOrder = true;
  bool storedOrderUsed[PAGE_COUNT] = {};
  for (uint8_t page = 0; page < PAGE_COUNT; ++page) {
    pageDurationMs[page] = constrain(pageDurationMs[page], 2000UL, 60000UL);
    if (pageOrder[page] >= PAGE_COUNT || storedOrderUsed[pageOrder[page]]) {
      validStoredOrder = false;
    } else {
      storedOrderUsed[pageOrder[page]] = true;
    }
  }
  if (!validStoredOrder) {
    for (uint8_t page = 0; page < PAGE_COUNT; ++page) pageOrder[page] = page;
  }
  bool anyStoredPageEnabled = false;
  for (uint8_t page = 0; page < PAGE_COUNT; ++page) {
    anyStoredPageEnabled |= pageEnabled[page];
  }
  if (!anyStoredPageEnabled) pageEnabled[0] = true;
  lowLuxThreshold = constrain(lowLuxThreshold, 1.0f, 500.0f);
  highLuxThreshold = constrain(highLuxThreshold, 50.0f, 50000.0f);
  if (highLuxThreshold <= lowLuxThreshold) highLuxThreshold = lowLuxThreshold + 50.0f;
  updateColors();

#if FLIGHTWALL_HAS_MATRIX
  Wire.begin(LIGHT_SENSOR_SDA_PIN, LIGHT_SENSOR_SCL_PIN);
#else
  // The generic N16R8 board has no fixed STEMMA connector. GPIO 16/17 are
  // the documented default I2C connection for optional sensors.
  Wire.begin(STEMMA_SDA_PIN, STEMMA_SCL_PIN);
#endif
  Wire.setTimeOut(50);
#if FLIGHTWALL_HAS_MATRIX
  environmentWire.begin(STEMMA_SDA_PIN, STEMMA_SCL_PIN);
  environmentWire.setTimeOut(50);
  findLightSensor();
#endif
  findEnvironmentSensor();

#if FLIGHTWALL_HAS_MATRIX
  bootHeadingText = String("START ") + uiText("BLICK ", "VIEW ") +
      String(bootHeadingDegrees(viewHeading)) + uiText(" GRAD", " DEG");
  bootSiteText = displayAscii(siteName.length() ? siteName :
      String(uiText("Standort nicht benannt", "Site not named")));
  drawStatus("FLIGHTWALL", uiText("VERBINDET...", "CONNECTING..."));
#endif
  if(!AdsbPeerPacing::begin())Serial.println("ADS-B coordination unavailable");
  if (xTaskCreatePinnedToCore(mqttTask,"mqtt",8192,nullptr,tskIDLE_PRIORITY,&mqttTaskHandle,0)!=pdPASS) {
    Serial.println("Cannot create MQTT task");while(true)delay(1000);
  }
  if (xTaskCreatePinnedToCore(webTask, "web", 12288, nullptr, tskIDLE_PRIORITY,
                              &webTaskHandle, 0) != pdPASS) {
    Serial.println("Cannot create web task");
    while (true) delay(1000);
  }
  if (xTaskCreatePinnedToCore(
          networkTask, "network", 12288, nullptr, tskIDLE_PRIORITY,
          &networkTaskHandle, 0) != pdPASS) {
    drawStatus(uiText("NETZWERK", "NETWORK"), uiText("TASK FEHLER", "TASK ERROR"));
    while (true) delay(1000);
  }
}


void serviceMatrixDiagnostics(uint32_t now) {
  static uint32_t lastSample = 0;
  if (lastSample == 0) {
    lastSample = now;
    matrix.getFrameCount();
    return;
  }
  const uint32_t elapsed = now - lastSample;
  if (elapsed < 1000) return;
  const uint32_t frameCount = matrix.getFrameCount();
  matrixRefreshHz = static_cast<uint32_t>(
      (static_cast<uint64_t>(frameCount) * 1000ULL) /
      elapsed);
  lastSample = now;
#ifdef FLIGHTWALL_TIMING_DIAG
  static uint32_t lastTimingLog=0;
  if(now-lastTimingLog>=30000 && matrixTimingDisplaySnapshot.available() &&
      _PM_timingSnapshot(&matrixTimingDisplaySnapshot[0])){
    lastTimingLog=now;const auto&snapshot=matrixTimingDisplaySnapshot[0];const unsigned mhz=ESP.getCpuFreqMHz();
    for(unsigned p=0;p<FW_TIMING_PLANES;++p)
      Serial.printf("Matrix timing P%u n=%lu T0=%.3fus period=%.3fus irq=%.3fus OE=%.3fus stop/start=%.3f/%.3fus DMA prep/observed=%.3f/%.3fus counter=%.3fus\r\n",
          p,static_cast<unsigned long>(snapshot.plane[p][FW_IRQ_INTERVAL].count),
          matrixTimingMean(snapshot,p,FW_BASE_BEFORE,mhz),matrixTimingMean(snapshot,p,FW_REQUESTED_PERIOD,mhz),
          matrixTimingMean(snapshot,p,FW_IRQ_INTERVAL,mhz),matrixTimingMean(snapshot,p,FW_OE_WINDOW,mhz),
          matrixTimingMean(snapshot,p,FW_TIMER_STOP,mhz),matrixTimingMean(snapshot,p,FW_TIMER_START,mhz),
          matrixTimingMean(snapshot,p,FW_DMA_PREPARE,mhz),matrixTimingMean(snapshot,p,FW_DMA_OBSERVED,mhz),
          matrixTimingMean(snapshot,p,FW_STOPPED_COUNTER,mhz));
  }
#endif
}


uint32_t displayDrawIntervalMs() {
#if FLIGHTWALL_HAS_MATRIX
  if (aircraftFinderOverlay.active()) return 50;
  if (christmasPreviewRequest.load() || christmasPreviewFigure != ChristmasIdle::Figure::None) return 50;
#endif
  if (wifiSetupAccessPointActive || bootScreenVisible) return 50;
  if (otaPreparing || otaInProgress || routeCacheWritePreparing ||
      routeCacheWriteInProgress || settingsWritePreparing ||
      settingsWriteInProgress || displayTestActive ||
      transitionPhase != TransitionPhase::Normal ||
      static_cast<int32_t>(brightnessMessageUntil - millis()) > 0) {
    return 50;
  }
#if FLIGHTWALL_HAS_MATRIX && FLIGHTWALL_MATRIX_HEIGHT == 64
  // Persistent radar and scrolling pages share a smooth 40 Hz render cadence.
  return RADAR_SWEEP_DRAW_INTERVAL_MS;
#endif
  if (!aircraftIsInsideDisplayRadius()) {
#if FLIGHTWALL_HAS_MATRIX
    if (airportBoardSetting.load(std::memory_order_relaxed) & AirportBoard::Enabled) return 25;
    if (matrixRainEnabled.load(std::memory_order_relaxed) ||
        christmasIdleEnabled.load(std::memory_order_relaxed)) return 50;
    if (!environmentIdleDisplayEnabled && pageEnabled[7]) {
      if (!radarSweepIntervalSeconds) return 500;
      if (!radarSweepStarted) return 25;
      const uint16_t sweepDuration = radarSweepDurationMs.load(std::memory_order_relaxed);
      const uint32_t cycleMs = RadarSweep::cycleMs(radarSweepIntervalSeconds, sweepDuration);
      const uint32_t elapsed = (millis() - radarSweepStarted) % cycleMs;
      if (elapsed < sweepDuration)
        return RADAR_SWEEP_DRAW_INTERVAL_MS;
      return min(250U, cycleMs - elapsed);
    }
#endif
    return 500;
  }
#if FLIGHTWALL_HAS_MATRIX
  if (matrixSimplePages.load(std::memory_order_relaxed)) return 50;
#endif
  if (currentPageSlot < PAGE_COUNT) {
    const uint8_t page = pageOrder[currentPageSlot];
    // Route-name and custom-text pages scroll pixel by pixel. The compact
    // airport page can also contain scrolling multi-hop routes.
    if (page == 7) {
      if (!radarSweepIntervalSeconds) return 250;
      if (!radarSweepStarted) return 25;
      const uint16_t sweepDuration = radarSweepDurationMs.load(std::memory_order_relaxed);
      const uint32_t cycleMs = RadarSweep::cycleMs(radarSweepIntervalSeconds, sweepDuration);
      const uint32_t elapsed = (millis() - radarSweepStarted) % cycleMs;
      if (elapsed < sweepDuration)
        return RADAR_SWEEP_DRAW_INTERVAL_MS;
      return min(250U, cycleMs - elapsed);
    }
    if (page == 4 && customScrollSpeed == 2) return 25;
    if (page == 2 || page == 3 || page == 4 || page == 6) return 50;
  }
  // Static pages only need a periodic deadline check; ADS-B changes and page
  // changes are detected comfortably within a quarter second.
  return 250;
}


void serviceStatusLed() {
  LedStatus target = LedStatus::Healthy;
  const uint32_t now = millis();
  if (flight.emergency) {
    target = LedStatus::Emergency;
  } else if (otaPreparing || otaInProgress) {
    target = LedStatus::Updating;
  } else if (static_cast<int32_t>(statusLedErrorUntil - now) > 0) {
    target = LedStatus::Error;
  } else if (wifiSetupAccessPointActive) {
    target = LedStatus::Setup;
  } else if (WiFi.status() != WL_CONNECTED) {
    target = LedStatus::Connecting;
  } else if (lastError.length()) {
    target = LedStatus::Warning;
  }
  setStatusLed(target);
  updateStatusLed(quietHoursAreActive());
}


#if FLIGHTWALL_HAS_MATRIX
void serviceMatrixOrientation(uint32_t now) {
  static uint32_t lastRead=0,lastProbe=0,lastSample=0;
  static uint8_t failures=0;
  if (uint32_t(now-lastRead)<100U) return;
  lastRead=now;
  if (!orientationSensorAvailable.load() && (!lastProbe || uint32_t(now-lastProbe)>=30000U)) {
    lastProbe=now;lastSample=now;failures=0;
    orientationSensorAvailable.store(orientationSensor.begin(environmentWire));
    orientationSensorAddress.store(orientationSensor.address());
    Serial.printf("LIS3DH orientation sensor: %s (0x%02X)\r\n", orientationSensorAvailable.load()?"ready":"not found", orientationSensorAddress.load());
  }
  if (orientationSensorAvailable.load()) {
    float x,y,z;
    const auto result=orientationSensor.read(environmentWire,x,y,z);
    if (result==AutoMatrixOrientation::Lis3dh::Sample) {
      failures=0;lastSample=now;
      orientationX.store(x);orientationY.store(y);orientationZ.store(z);
      orientationDetector.sample(now,x,y,z);
    } else {
      if (result==AutoMatrixOrientation::Lis3dh::Error || uint32_t(now-lastSample)>300U) orientationDetector.missing();
      if ((result==AutoMatrixOrientation::Lis3dh::Error && ++failures>=3) || uint32_t(now-lastSample)>5000U) {
        orientationSensorAvailable.store(false);
        orientationSensorAddress.store(0);
      }
    }
  } else orientationDetector.missing();
  orientationStable.store(orientationDetector.stable());
  matrixEffectiveRotation180.store(orientationDetector.effective(matrixOrientationMode.load(),matrixAutoInvert.load(),matrixRotation180.load()));
}
#endif

void sampleCrashContext(uint32_t now) {
  static uint32_t last = 0;
  if (uint32_t(now - last) < 1000U) return;
  last = now;
  CrashDiagnostics::Snapshot snapshot{};
  snapshot.uptimeMs = now;
  const time_t epoch = time(nullptr);
  snapshot.epoch = epoch > 1600000000 ? static_cast<uint32_t>(epoch) : 0;
  snapshot.freeInternal = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  snapshot.largestInternal = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  snapshot.minimumInternal = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  snapshot.freePsram = ESP.getFreePsram();
  snapshot.webStack = webTaskHandle ? uxTaskGetStackHighWaterMark(webTaskHandle) * sizeof(StackType_t) : 0;
  snapshot.networkStack = networkTaskHandle ? uxTaskGetStackHighWaterMark(networkTaskHandle) * sizeof(StackType_t) : 0;
  snapshot.mqttStack = mqttTaskHandle ? uxTaskGetStackHighWaterMark(mqttTaskHandle) * sizeof(StackType_t) : 0;
  snapshot.displayStack = displayTaskHandle ? uxTaskGetStackHighWaterMark(displayTaskHandle) * sizeof(StackType_t) : 0;
  snapshot.networkPhase = static_cast<uint32_t>(activeNetworkPhase);
  snapshot.displayPhase = activeRenderedPage >= 0 ? static_cast<uint32_t>(activeRenderedPage) : UINT32_MAX;
  CrashDiagnostics::sample(snapshot);
}

void loop() {
  const uint32_t now = millis();
  sampleCrashContext(now);
  syncNetworkState();
  serviceStatusLed();
#if FLIGHTWALL_HAS_MATRIX
  handleBrightnessButtons();
  serviceLightSensor();
  serviceMatrixOrientation(now);
#endif
  serviceEnvironmentSensor();
  serviceEnvironmentWeather();
#if FLIGHTWALL_HAS_MATRIX
  const bool bootWasVisible = bootScreenVisible;
  bootScreenVisible = bootScreen.update(now, WiFi.status() == WL_CONNECTED,
      wifiSetupAccessPointActive, flight.emergency,
      displayEnabled && !quietHoursAreActive());
  serviceMatrixDiagnostics(now);
  if (!automaticBrightnessEnabled && brightnessIndex != manualBrightnessIndex) {
    applyBrightnessIndex(manualBrightnessIndex, false);
  }

  static uint32_t lastDraw = 0;
  if (bootWasVisible != bootScreenVisible || now - lastDraw >= displayDrawIntervalMs()) {
    lastDraw = now;
    drawDisplay();
  }
#else
  (void)now;
#endif
  delay(10);
}
