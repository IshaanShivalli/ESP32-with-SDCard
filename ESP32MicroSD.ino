#include "esp_camera.h"
#include <WiFi.h>
#include <WebServer.h>
#include <SD_MMC.h>
#include <LittleFS.h>

//================ WIFI ==================
const char* ssid = "daf6net";
const char* password = "NOTYOURNET";

WebServer server(80);

//=========== AI THINKER CAMERA PINS ===========
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27

#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5

#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

//============ PHOTO TIMER ============
unsigned long lastCapture = 0;
const unsigned long captureInterval = 15000; // 15 sec

//======================================
void startCamera()
{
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

    if(psramFound())
    {
        config.frame_size = FRAMESIZE_SVGA;
        config.jpeg_quality = 12;
        config.fb_count = 2;
    }
    else
    {
        config.frame_size = FRAMESIZE_VGA;
        config.jpeg_quality = 15;
        config.fb_count = 1;
    }

    esp_err_t err = esp_camera_init(&config);

    if(err != ESP_OK)
    {
        Serial.printf("Camera init failed: 0x%x\n", err);
        while(true);
    }

    Serial.println("Camera initialized");
}

//======================================
void takePhoto()
{
    Serial.println("Capturing...");

    camera_fb_t *fb = esp_camera_fb_get();

    if(!fb)
    {
        Serial.println("Capture failed");
        return;
    }

    String filename =
        "/" +
        String(millis()/1000) +
        ".jpg";

    File file = SD_MMC.open(filename, FILE_WRITE);

    if(!file)
    {
        Serial.println("File open failed");
        esp_camera_fb_return(fb);
        return;
    }

    size_t written =
        file.write(fb->buf, fb->len);

    file.close();

    if(written == fb->len)
    {
        Serial.print("Saved: ");
        Serial.print(filename);
        Serial.print("  Size=");
        Serial.println(fb->len);
    }
    else
    {
        Serial.println("Save failed");
    }

    esp_camera_fb_return(fb);
}

//======================================
void handleRoot()
{
    File file = LittleFS.open("/index.html");

    if(!file)
    {
        server.send(404,
                    "text/plain",
                    "index.html missing");
        return;
    }

    server.streamFile(file,
                      "text/html");

    file.close();
}

//======================================
void handleList()
{
    String json = "[";

    File root = SD_MMC.open("/");

    bool first = true;

    while(true)
    {
        File file = root.openNextFile();

        if(!file)
            break;

        String name = file.name();

        if(!first)
            json += ",";

        json += "\"";
        json += name;
        json += "\"";

        first = false;
    }

    json += "]";

    server.send(200,
                "application/json",
                json);
}

//======================================
void handlePhoto()
{
    String name =
        server.arg("name");

    File file =
        SD_MMC.open("/" + name);

    if(!file)
    {
        server.send(404,
                    "text/plain",
                    "Not found");
        return;
    }

    server.streamFile(file,
                      "image/jpeg");

    file.close();
}

//======================================
void handleDelete()
{
    String name =
        server.arg("name");

    SD_MMC.remove("/" + name);

    server.send(200,
                "text/plain",
                "OK");
}

//======================================
void setup()
{
    Serial.begin(115200);

    Serial.println();

    startCamera();

    if(!SD_MMC.begin())
    {
        Serial.println(
            "SD mount failed");
        while(true);
    }

    Serial.println(
        "SD initialized");

    if(!LittleFS.begin())
    {
        Serial.println(
            "LittleFS failed");
        while(true);
    }

    Serial.println(
        "LittleFS initialized");

    WiFi.begin(ssid,
               password);

    Serial.print(
        "Connecting");

    while(WiFi.status()
          != WL_CONNECTED)
    {
        delay(500);
        Serial.print(".");
    }

    Serial.println();
    Serial.print(
        "IP: ");

    Serial.println(
        WiFi.localIP());

    server.on("/",
              handleRoot);

    server.on("/list",
              handleList);

    server.on("/photo",
              handlePhoto);

    server.on("/delete",
              handleDelete);

    server.begin();

    Serial.println(
        "Web server started");

    // first photo immediately
    takePhoto();
    lastCapture = millis();
}

//======================================
void loop()
{
    server.handleClient();

    if(millis() - lastCapture
       >= captureInterval)
    {
        lastCapture =
            millis();

        takePhoto();
    }
}