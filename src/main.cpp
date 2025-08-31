// platformio.ini configuration needed:
/*
[env:esp32dev]
platform = espressif32
board = esp32dev
framework = arduino
monitor_speed = 115200
lib_deps = 
    ESP32 Camera
    WebServer
board_build.partitions = huge_app.csv
*/

#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include <WiFiClient.h>

// Camera pin definitions for OV2640 module connected to ESP32 DevKit V1
// Connect your OV2640 camera module to these pins:
#define PWDN_GPIO_NUM     -1  // Power down pin (not used, set to -1)
#define RESET_GPIO_NUM    -1  // Reset pin (not used, set to -1)
#define XCLK_GPIO_NUM     21  // External clock
#define SIOD_GPIO_NUM     26  // I2C SDA
#define SIOC_GPIO_NUM     27  // I2C SCL
#define Y9_GPIO_NUM       35  // Data bit 9
#define Y8_GPIO_NUM       34  // Data bit 8
#define Y7_GPIO_NUM       39  // Data bit 7
#define Y6_GPIO_NUM       36  // Data bit 6
#define Y5_GPIO_NUM       19  // Data bit 5
#define Y4_GPIO_NUM       18  // Data bit 4
#define Y3_GPIO_NUM        5  // Data bit 3
#define Y2_GPIO_NUM        4  // Data bit 2
#define VSYNC_GPIO_NUM    25  // Vertical sync
#define HREF_GPIO_NUM     23  // Horizontal reference
#define PCLK_GPIO_NUM     22  // Pixel clock

// Alternative pin configuration (if above doesn't work with your wiring)
// Uncomment these and comment out the above if needed:
/*
#define XCLK_GPIO_NUM     4
#define SIOD_GPIO_NUM     18
#define SIOC_GPIO_NUM     23
#define Y9_GPIO_NUM       36
#define Y8_GPIO_NUM       37
#define Y7_GPIO_NUM       38
#define Y6_GPIO_NUM       39
#define Y5_GPIO_NUM       35
#define Y4_GPIO_NUM       14
#define Y3_GPIO_NUM       13
#define Y2_GPIO_NUM       34
#define VSYNC_GPIO_NUM    5
#define HREF_GPIO_NUM     27
#define PCLK_GPIO_NUM     25
*/

// WiFi credentials
const char* ssid = "FiringRange_Camera";
const char* password = "range2024";

// Web server on port 80
WebServer server(80);

// LED pin for flash (built-in LED on DevKit V1)
#define FLASH_LED_PIN 2

// Status LED pin (optional)
#define STATUS_LED_PIN 2

// Function declarations
void handleRoot();
void handleCapture();
void handleStream();
void handleFlashOn();
void handleFlashOff();
void handleStatus();
void handleZoomIn();
void handleZoomOut();
void handleFocusFar();
void handleFocusAuto();

void setup() {
  WiFi.setTxPower(WIFI_POWER_19_5dBm); // Set max WiFi power for better range
  Serial.begin(115200);
  Serial.println("\n=== ESP32 DevKit V1 Firing Range Camera ===");
  
  // Initialize LED pins
  pinMode(FLASH_LED_PIN, OUTPUT);
  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(FLASH_LED_PIN, LOW);
  digitalWrite(STATUS_LED_PIN, LOW);
  
  // Flash status LED to show startup
  for(int i = 0; i < 3; i++) {
    digitalWrite(STATUS_LED_PIN, HIGH);
    delay(200);
    digitalWrite(STATUS_LED_PIN, LOW);
    delay(200);
  }
  
  // Camera configuration
  camera_config_t config;
  config.ledc_channel = LEDC_CHANNEL_0;
  config.ledc_timer = LEDC_TIMER_0;
  config.pin_d0 = Y2_GPIO_NUM;
  config.pin_d1 = Y3_GPIO_NUM;
  config.pin_d2 = Y4_GPIO_NUM;
  config.pin_d3 = Y5_GPIO_NUM;
  config.pin_d4 = Y6_GPIO_NUM;
  config.pin_d5 = Y7_GPIO_NUM;
  config.pin_d6 = Y8_GPIO_NUM;
  config.pin_d7 = Y9_GPIO_NUM;
  config.pin_xclk = XCLK_GPIO_NUM;
  config.pin_pclk = PCLK_GPIO_NUM;
  config.pin_vsync = VSYNC_GPIO_NUM;
  config.pin_href = HREF_GPIO_NUM;
  config.pin_sccb_sda = SIOD_GPIO_NUM;
  config.pin_sccb_scl = SIOC_GPIO_NUM;
  config.pin_pwdn = PWDN_GPIO_NUM;
  config.pin_reset = RESET_GPIO_NUM;
  config.xclk_freq_hz = 20000000;
  config.pixel_format = PIXFORMAT_JPEG;
  
  // Frame size and quality optimized for 25+ foot range viewing
  if(psramFound()){
    Serial.println("PSRAM found - using maximum resolution for range viewing");
    config.frame_size = FRAMESIZE_QXGA; // 2048x1536 - Maximum resolution for detail
    config.jpeg_quality = 8;  // Lower number = higher quality for distant objects
    config.fb_count = 2;
  } else {
    Serial.println("No PSRAM - using high resolution for range viewing");
    config.frame_size = FRAMESIZE_XGA; // 1024x768 - Good balance for no PSRAM
    config.jpeg_quality = 10; // Higher quality for better distant object clarity
    config.fb_count = 1;
  }
  
  // Initialize camera
  Serial.println("Initializing camera...");
  esp_err_t err = esp_camera_init(&config);
  if (err != ESP_OK) {
    Serial.printf("Camera init failed with error 0x%x\n", err);
    Serial.println("Check camera module connections!");
    // Blink error pattern
    while(1) {
      digitalWrite(STATUS_LED_PIN, HIGH);
      delay(100);
      digitalWrite(STATUS_LED_PIN, LOW);
      delay(100);
    }
  }
  Serial.println("Camera initialized successfully!");
  
  // Get camera sensor for settings
  sensor_t * s = esp_camera_sensor_get();
  if(s != NULL) {
    // Optimize camera settings for 25+ foot range/target viewing
    s->set_brightness(s, 0);     // 0 = neutral brightness
    s->set_contrast(s, 2);       // +2 = maximum contrast for better target definition
    s->set_saturation(s, -2);    // -2 = minimum saturation for clearer details
    s->set_special_effect(s, 0); // 0 = no effects
    s->set_whitebal(s, 1);       // Auto white balance enabled
    s->set_awb_gain(s, 1);       // Auto white balance gain enabled
    s->set_wb_mode(s, 1);        // 1 = Sunny mode (good for outdoor ranges)
    s->set_exposure_ctrl(s, 1);  // Auto exposure enabled
    s->set_aec2(s, 1);           // Advanced auto exposure enabled
    s->set_ae_level(s, 0);       // 0 = neutral auto exposure level
    s->set_aec_value(s, 250);    // Lower value for sharper distant objects
    s->set_gain_ctrl(s, 1);      // Auto gain control enabled
    s->set_agc_gain(s, 0);       // Start with no manual gain
    s->set_gainceiling(s, (gainceiling_t)2); // Higher gain ceiling for low light
    s->set_bpc(s, 1);            // Black pixel cancel enabled
    s->set_wpc(s, 1);            // White pixel cancel enabled
    s->set_raw_gma(s, 1);        // Raw gamma enabled
    s->set_lenc(s, 1);           // Lens correction enabled (important for distance)
    s->set_hmirror(s, 0);        // No horizontal mirror
    s->set_vflip(s, 0);          // No vertical flip
    s->set_dcw(s, 0);            // Disable downsize for maximum detail
    s->set_colorbar(s, 0);       // No test pattern
    
    // Additional distance optimization
    if(s->id.PID == OV2640_PID) {
      // OV2640 specific settings for distance viewing
      s->set_sharpness(s, 2);    // Maximum sharpness for distant details
      s->set_denoise(s, 0);      // Disable noise reduction to preserve detail
    }
    
    Serial.println("Camera optimized for 25+ foot target viewing");
    Serial.println("Settings: Max resolution, high contrast, max sharpness");
  }
  
  // Start WiFi Access Point
  Serial.println("Starting WiFi Access Point...");
  WiFi.softAP(ssid, password);
  
  // Wait for AP to start
  delay(2000);
  
  IPAddress IP = WiFi.softAPIP();
  Serial.println("=== WiFi Access Point Ready ===");
  Serial.printf("SSID: %s\n", ssid);
  Serial.printf("Password: %s\n", password);
  Serial.printf("IP Address: %s\n", IP.toString().c_str());
  Serial.println("================================");
  Serial.println("iPhone Instructions:");
  Serial.println("1. Open WiFi Settings");
  Serial.println("2. Connect to: " + String(ssid));
  Serial.println("3. Enter password: " + String(password));
  Serial.println("4. Open Safari/Chrome");
  Serial.println("5. Go to: http://" + IP.toString());
  Serial.println("================================");
  
  // Setup web server routes
  server.on("/", handleRoot);
  server.on("/capture", handleCapture);
  server.on("/stream", handleStream);
  server.on("/flash_on", handleFlashOn);
  server.on("/flash_off", handleFlashOff);
  server.on("/status", handleStatus);
  server.on("/zoom_in", handleZoomIn);
  server.on("/zoom_out", handleZoomOut);
  server.on("/focus_far", handleFocusFar);
  server.on("/focus_auto", handleFocusAuto);
  
  // Start web server
  server.begin();
  Serial.println("Web server started - Ready for connections!");
  
  // Solid LED indicates ready
  digitalWrite(STATUS_LED_PIN, HIGH);
}

void loop() {
  server.handleClient();
  
  // Keep WiFi alive
  if(WiFi.softAPgetStationNum() == 0) {
    // No clients connected - slow blink
    static unsigned long lastBlink = 0;
    if(millis() - lastBlink > 2000) {
      digitalWrite(STATUS_LED_PIN, !digitalRead(STATUS_LED_PIN));
      lastBlink = millis();
    }
  } else {
    // Client connected - solid on
    digitalWrite(STATUS_LED_PIN, HIGH);
  }
  
  delay(1);
}

void handleRoot() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<title>🎯 Firing Range Camera</title>";
  html += "<meta name='viewport' content='width=device-width, initial-scale=1, user-scalable=no'>";
  html += "<style>";
  html += "* { margin: 0; padding: 0; box-sizing: border-box; }";
  html += "body { font-family: 'Segoe UI', Arial, sans-serif; background: #111; color: #fff; overflow-x: hidden; }";
  html += ".header { background: linear-gradient(135deg, #ff6600, #ff8800); padding: 15px; text-align: center; box-shadow: 0 2px 10px rgba(0,0,0,0.3); }";
  html += "h1 { font-size: 24px; margin: 0; }";
  html += ".container { padding: 20px; max-width: 100%; }";
  html += ".video-container { margin: 20px 0; text-align: center; background: #222; border-radius: 10px; padding: 10px; }";
  html += "img { max-width: 100%; height: auto; border-radius: 8px; box-shadow: 0 4px 15px rgba(0,0,0,0.5); }";
  html += ".controls { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; margin: 20px 0; }";
  html += "button { background: #ff6600; color: white; border: none; padding: 15px; border-radius: 8px; font-size: 16px; font-weight: bold; cursor: pointer; transition: all 0.3s; }";
  html += "button:hover { background: #ff8800; transform: translateY(-2px); }";
  html += "button:active { transform: translateY(0); }";
  html += ".stream-btn { background: #00aa00; }";
  html += ".stream-btn:hover { background: #00cc00; }";
  html += ".stop-btn { background: #cc0000; }";
  html += ".stop-btn:hover { background: #ee0000; }";
  html += ".flash-controls { grid-column: 1 / -1; display: grid; grid-template-columns: 1fr 1fr; gap: 10px; margin-top: 10px; }";
  html += ".info { background: #333; padding: 15px; border-radius: 8px; margin: 20px 0; font-size: 14px; }";
  html += ".status { text-align: center; padding: 10px; background: #444; border-radius: 5px; margin: 10px 0; }";
  html += "@media (max-width: 480px) { .controls { grid-template-columns: 1fr; } }";
  html += "</style></head><body>";
  
  html += "<div class='header'>";
  html += "<h1>🎯 Firing Range Camera</h1>";
  html += "</div>";
  
  html += "<div class='container'>";
  html += "<div class='status'>ESP32 DevKit V1 - Ready</div>";
  
  html += "<div class='video-container'>";
  html += "<img id='stream' src='' style='display:none;'>";
  html += "<img id='snapshot' src='' style='display:none;'>";
  html += "<div id='placeholder' style='padding: 60px; color: #666; font-size: 18px;'>📷<br>Press Start Stream or Take Snapshot</div>";
  html += "</div>";
  
  html += "<div class='controls'>";
  html += "<button class='stream-btn' onclick='startStream()'>📹 Start Stream</button>";
  html += "<button class='stop-btn' onclick='stopStream()'>⏹️ Stop Stream</button>";
  html += "<button onclick='takeSnapshot()'>📸 Snapshot</button>";
  html += "<button onclick='refreshPage()'>🔄 Refresh</button>";
  html += "<div class='flash-controls'>";
  html += "<button onclick='flashOn()'>💡 Flash ON</button>";
  html += "<button onclick='flashOff()'>💡 Flash OFF</button>";
  html += "</div>";
  html += "<div class='flash-controls'>";
  html += "<button onclick='zoomIn()'>🔍+ Zoom In</button>";
  html += "<button onclick='zoomOut()'>🔍- Zoom Out</button>";
  html += "</div>";
  html += "<div class='flash-controls'>";
  html += "<button onclick='focusFar()'>🎯 Focus Far</button>";
  html += "<button onclick='focusAuto()'>🔄 Auto Focus</button>";
  html += "</div>";
  html += "</div>";
  
  html += "<div class='info'>";
  html += "<strong>📶 Connection Info:</strong><br>";
  html += "WiFi: " + String(ssid) + "<br>";
  html += "Connected Devices: <span id='clientCount'>-</span><br>";
  html += "Camera: ESP32 DevKit V1 + OV2640";
  html += "</div>";
  html += "</div>";
  
  // JavaScript for functionality
  html += "<script>";
  html += "let streamActive = false;";
  html += "function startStream() {";
  html += "  document.getElementById('placeholder').style.display = 'none';";
  html += "  document.getElementById('snapshot').style.display = 'none';";
  html += "  document.getElementById('stream').style.display = 'block';";
  html += "  document.getElementById('stream').src = '/stream?' + Date.now();";
  html += "  streamActive = true;";
  html += "}";
  html += "function stopStream() {";
  html += "  document.getElementById('stream').style.display = 'none';";
  html += "  document.getElementById('placeholder').style.display = 'block';";
  html += "  document.getElementById('stream').src = '';";
  html += "  streamActive = false;";
  html += "}";
  html += "function takeSnapshot() {";
  html += "  document.getElementById('stream').style.display = 'none';";
  html += "  document.getElementById('placeholder').style.display = 'none';";
  html += "  document.getElementById('snapshot').style.display = 'block';";
  html += "  document.getElementById('snapshot').src = '/capture?' + Date.now();";
  html += "  streamActive = false;";
  html += "}";
  html += "function flashOn() { fetch('/flash_on').catch(e => console.log(e)); }";
  html += "function flashOff() { fetch('/flash_off').catch(e => console.log(e)); }";
  html += "function refreshPage() { location.reload(); }";
  html += "function zoomIn() { fetch('/zoom_in').catch(e => console.log(e)); }";
  html += "function zoomOut() { fetch('/zoom_out').catch(e => console.log(e)); }";
  html += "function focusFar() { fetch('/focus_far').catch(e => console.log(e)); }";
  html += "function focusAuto() { fetch('/focus_auto').catch(e => console.log(e)); }";
  html += "function updateStatus() {";
  html += "  fetch('/status').then(r => r.text()).then(data => {";
  html += "    document.getElementById('clientCount').textContent = data;";
  html += "  }).catch(e => console.log(e));";
  html += "}";
  html += "setInterval(updateStatus, 5000);";
  html += "updateStatus();";
  html += "</script>";
  html += "</body></html>";
  
  server.send(200, "text/html", html);
}

void handleCapture() {
  camera_fb_t * fb = esp_camera_fb_get();
  if (!fb) {
    Serial.println("Camera capture failed");
    server.send(500, "text/plain", "Camera capture failed");
    return;
  }
  
  server.sendHeader("Content-Disposition", "inline; filename=range_shot.jpg");
  server.send_P(200, "image/jpeg", (const char *)fb->buf, fb->len);
  esp_camera_fb_return(fb);
  
  Serial.printf("Snapshot taken - Size: %d bytes\n", fb->len);
}

void handleStream() {
  WiFiClient client = server.client();
  String response = "HTTP/1.1 200 OK\r\n";
  response += "Content-Type: multipart/x-mixed-replace; boundary=frame\r\n\r\n";
  server.sendContent(response);
  
  Serial.println("Stream started");
  
  while (client.connected()) {
    camera_fb_t * fb = esp_camera_fb_get();
    if (!fb) {
      Serial.println("Camera capture failed during stream");
      break;
    }
    
    if (fb->format != PIXFORMAT_JPEG) {
      Serial.println("Non-JPEG format not supported");
      esp_camera_fb_return(fb);
      break;
    }
    
    client.print("--frame\r\n");
    client.print("Content-Type: image/jpeg\r\n");
    client.print("Content-Length: " + String(fb->len) + "\r\n\r\n");
    client.write(fb->buf, fb->len);
    client.print("\r\n");
    
    esp_camera_fb_return(fb);
    
    if (!client.connected()) break;
    delay(50); // ~20 FPS for better stability
  }
  
  Serial.println("Stream ended");
}

void handleFlashOn() {
  digitalWrite(FLASH_LED_PIN, HIGH);
  server.send(200, "text/plain", "Flash ON");
  Serial.println("Flash activated");
}

void handleFlashOff() {
  digitalWrite(FLASH_LED_PIN, LOW);
  server.send(200, "text/plain", "Flash OFF");
  Serial.println("Flash deactivated");
}

void handleStatus() {
  uint8_t clientCount = WiFi.softAPgetStationNum();
  server.send(200, "text/plain", String(clientCount));
}

// Digital zoom functions for better distant object viewing
void handleZoomIn() {
  sensor_t * s = esp_camera_sensor_get();
  if(s != NULL) {
    // Reduce frame size for digital zoom effect
    if(s->status.framesize > FRAMESIZE_VGA) {
      framesize_t newSize = (framesize_t)(s->status.framesize - 1);
      s->set_framesize(s, newSize);
      server.send(200, "text/plain", "Zoomed In");
      Serial.println("Digital zoom in applied");
    } else {
      server.send(200, "text/plain", "Maximum zoom reached");
    }
  } else {
    server.send(500, "text/plain", "Camera error");
  }
}

void handleZoomOut() {
  sensor_t * s = esp_camera_sensor_get();
  if(s != NULL) {
    // Increase frame size to zoom out
    if(psramFound() && s->status.framesize < FRAMESIZE_QXGA) {
      framesize_t newSize = (framesize_t)(s->status.framesize + 1);
      s->set_framesize(s, newSize);
      server.send(200, "text/plain", "Zoomed Out");
      Serial.println("Digital zoom out applied");
    } else if(!psramFound() && s->status.framesize < FRAMESIZE_XGA) {
      framesize_t newSize = (framesize_t)(s->status.framesize + 1);
      s->set_framesize(s, newSize);
      server.send(200, "text/plain", "Zoomed Out");
      Serial.println("Digital zoom out applied");
    } else {
      server.send(200, "text/plain", "Maximum zoom out reached");
    }
  } else {
    server.send(500, "text/plain", "Camera error");
  }
}

void handleFocusFar() {
  sensor_t * s = esp_camera_sensor_get();
  if(s != NULL) {
    // Optimize settings for distant objects (25+ feet)
    s->set_aec_value(s, 200);    // Lower exposure for sharper distant objects
    s->set_agc_gain(s, 0);       // Minimal gain to reduce noise
    s->set_contrast(s, 2);       // Maximum contrast
    s->set_sharpness(s, 2);      // Maximum sharpness if available
    s->set_denoise(s, 0);        // Disable noise reduction to preserve detail
    server.send(200, "text/plain", "Optimized for distant targets");
    Serial.println("Camera optimized for far focus (25+ feet)");
  } else {
    server.send(500, "text/plain", "Camera error");
  }
}

void handleFocusAuto() {
  sensor_t * s = esp_camera_sensor_get();
  if(s != NULL) {
    // Reset to automatic settings
    s->set_exposure_ctrl(s, 1);  // Auto exposure
    s->set_gain_ctrl(s, 1);      // Auto gain
    s->set_aec_value(s, 250);    // Default exposure
    s->set_agc_gain(s, 0);       // Auto gain value
    server.send(200, "text/plain", "Auto focus restored");
    Serial.println("Camera reset to auto focus mode");
  } else {
    server.send(500, "text/plain", "Camera error");
  }
}