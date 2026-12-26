# esp32_GDEY075T7

Code to display image in four gray scale on GDEY075T7 e-ink display using esp32 <br>

## Adding photos

1. Press the reset button on the ESP32, or power it on.
2. The first time, the display shows how to join its `ESP32_EPAPER` WiFi network. Do that and choose your home WiFi.
3. From any phone or computer on the same WiFi, open the address shown on the display (`http://epaper.local`).
4. Drop in photos. They are converted in the browser, saved to the SD card and added to the slideshow.

The page switches off when you press "Finish and start slideshow", after 10 minutes without use, or after
2 minutes if nobody opens it. While the display is awake, button 2 (GPIO33) also turns it on.

## Installing

    pio run -e esp32dev -t upload      # firmware, including the web page
    pio run -e esp32dev -t uploadfs    # fonts and HEIC decoder, from data/

To install over WiFi, use `-e esp32dev_ota` while the photo page is running.

`src/convert_image.py` still creates the same `.bin` files by hand.

## Third-party files

`data/libheif.js.gz` and `data/libheif.wasm.gz` are the unmodified, gzipped files from `libheif-wasm/` in
[libheif-js](https://github.com/catdad-experiments/libheif-js) 1.23.7 (LGPL-3.0). They are only loaded for
HEIC photos in browsers that cannot open HEIC themselves.
