
#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <TFT_eSPI.h>
#include <TJpg_Decoder.h>
#include <math.h>

TFT_eSPI tft = TFT_eSPI();

#define SD_CS 5

// Slideshow settings
#define IMAGE_FOLDER "/resized_photos"
#define MAX_IMAGES 118
#define IMAGE_DELAY 3000

String images[MAX_IMAGES];
int imageCount = 0;
int currentImage = 0;

unsigned long lastImageTime = 0;


// Check if file is a JPEG
bool isJPEG(String filename) {
    filename.toLowerCase();

    return filename.endsWith(".jpg") ||
           filename.endsWith(".jpeg");
}

// Image resizing variables
float resizeFactor = 1.0f;
int offsetX = 0;
int offsetY = 0;

// Draw resized JPEG blocks
bool drawJPEG(
    int16_t x,
    int16_t y,
    uint16_t w,
    uint16_t h,
    uint16_t *bitmap
) {
    // Calculate destination coordinates
    int dstX = offsetX + (int)floorf(x * resizeFactor);
    int dstY = offsetY + (int)floorf(y * resizeFactor);

    int dstRight = offsetX +
        (int)ceilf((x + w) * resizeFactor);

    int dstBottom = offsetY +
        (int)ceilf((y + h) * resizeFactor);

    int outW = dstRight - dstX;
    int outH = dstBottom - dstY;

    // Temporary buffer for resized pixels
    uint16_t scaledBitmap[32 * 32];

    if (outW <= 0 || outH <= 0 ||
        outW > 32 || outH > 32) {
        return false;
    }

    for (int dy = 0; dy < outH; dy++) {
        for (int dx = 0; dx < outW; dx++) {

            int srcX = (int)((dstX + dx - offsetX)
                             / resizeFactor) - x;

            int srcY = (int)((dstY + dy - offsetY)
                             / resizeFactor) - y;

            srcX = constrain(srcX, 0, w - 1);
            srcY = constrain(srcY, 0, h - 1);

            scaledBitmap[dy * outW + dx] =
                bitmap[srcY * w + srcX];
        }
    }

    // Display resized block
    tft.pushImage(dstX, dstY, outW, outH, scaledBitmap);

    return true;
}

// Scan SD card for images
void scanImages() {
    File folder = SD.open(IMAGE_FOLDER);

    if (!folder || !folder.isDirectory()) {
        Serial.println("Images folder not found!");
        return;
    }

    File file = folder.openNextFile();

    while (file && imageCount < MAX_IMAGES) {

        if (!file.isDirectory()) {

            String filename = String(file.name());

            if (isJPEG(filename)) {

                // Handle filenames returned with or without path
                if (!filename.startsWith("/")) {
                    filename = String(IMAGE_FOLDER) + "/" + filename;
                }

                images[imageCount] = filename;

                Serial.print("Found image: ");
                Serial.println(filename);

                imageCount++;
            }
        }

        file.close();
        file = folder.openNextFile();
    }

    folder.close();

    Serial.print("Total images found: ");
    Serial.println(imageCount);
}

void displayImage() {

    tft.fillScreen(TFT_BLACK);

    Serial.print("Displaying: ");
    Serial.println(images[currentImage]);

    uint16_t jpgWidth = 0;
    uint16_t jpgHeight = 0;

    JRESULT result = TJpgDec.getSdJpgSize(
        &jpgWidth,
        &jpgHeight,
        images[currentImage].c_str()
    );

    if (result != JDR_OK) {
        Serial.println("Failed to read JPEG dimensions!");
        return;
    }

    // JPEG scale is 1, so use the original dimensions
    float decodedWidth = jpgWidth;
    float decodedHeight = jpgHeight;

    // Calculate scaling needed to fit the screen
    float scaleX = (float)tft.width() / decodedWidth;
    float scaleY = (float)tft.height() / decodedHeight;

    resizeFactor = min(scaleX, scaleY);
    resizeFactor = min(resizeFactor, 1.0f);

    // Calculate final dimensions
    int finalWidth = decodedWidth * resizeFactor;
    int finalHeight = decodedHeight * resizeFactor;

    // Center the image
    offsetX = (tft.width() - finalWidth) / 2;
    offsetY = (tft.height() - finalHeight) / 2;

    Serial.print("Image dimensions: ");
    Serial.print(jpgWidth);
    Serial.print(" x ");
    Serial.println(jpgHeight);

    Serial.print("Position: ");
    Serial.print(offsetX);
    Serial.print(", ");
    Serial.println(offsetY);

    Serial.print("Final dimensions: ");
    Serial.print(finalWidth);
    Serial.print(" x ");
    Serial.println(finalHeight);

    // Draw the JPEG
    JRESULT drawResult = TJpgDec.drawSdJpg(
    0,
    0,
    images[currentImage].c_str()
    );

    Serial.print("Drawing result: ");
    Serial.println((int)drawResult);

    lastImageTime = millis();
}

void setup() {

    Serial.begin(115200);
    delay(500);

    // Initialize display
    tft.begin();
    tft.setRotation(1);
    tft.fillScreen(TFT_BLACK);

    // Initialize SD
    SPI.begin();

    if (!SD.begin(SD_CS, SPI, 4000000)) {
        Serial.println("SD initialization failed!");
        return;
    }

    Serial.println("SD initialized!");

    // Configure JPEG decoder
    TJpgDec.setJpgScale(1);
    TJpgDec.setSwapBytes(true);
    TJpgDec.setCallback(drawJPEG);

    // Find images
    scanImages();

    if (imageCount == 0) {

        Serial.println("No JPEG images found!");

        tft.setTextColor(TFT_RED);
        tft.drawString("NO IMAGES FOUND", 20, 100, 2);

        return;
    }

    // Start slideshow
    displayImage();
}

void loop() {

    if (imageCount == 0) return;

    if (millis() - lastImageTime >= IMAGE_DELAY) {

        currentImage++;

        if (currentImage >= imageCount) {
            currentImage = 0;
        }

        displayImage();
    }
}
