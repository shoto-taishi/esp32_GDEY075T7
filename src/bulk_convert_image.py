import os
from PIL import Image, ImageOps
import numpy as np

def resize_and_pad(image, target_width, target_height):
    # Ensure the image is correctly oriented
    image = ImageOps.exif_transpose(image)
    
    original_width, original_height = image.size
    aspect_ratio = original_width / original_height

    # Determine new dimensions based on aspect ratio
    if aspect_ratio > (target_width / target_height):
        new_width = target_width
        new_height = int(target_width / aspect_ratio)
    else:
        new_height = target_height
        new_width = int(target_height * aspect_ratio)
    
    # Resize the image
    resized_image = image.resize((new_width, new_height), Image.Resampling.LANCZOS)
    
    # Create a new image with padding
    new_image = Image.new("L", (target_width, target_height), 0)
    x_offset = (target_width - new_width) // 2
    y_offset = (target_height - new_height) // 2
    new_image.paste(resized_image, (x_offset, y_offset))
    
    return new_image


def calculate_thresholds(image_np):
    thresholds = [
        40,
        90,
        150
    ]
    return thresholds

def convert_to_grayscale_bitmaps(image, thresholds, target_width=800, target_height=480):
    image = image.convert('L')
    image_np = np.array(image)
    bitmap1 = bytearray()
    bitmap2 = bytearray()
    for y in range(target_height):
        for x in range(0, target_width, 8):
            byte1 = 0
            byte2 = 0
            for bit in range(8):
                if x + bit < target_width:
                    pixel_value = image_np[y, x + bit]
                    if pixel_value < thresholds[0]:
                        bit_value1 = 0
                        bit_value2 = 0  # black
                    elif pixel_value < thresholds[1]:
                        bit_value1 = 0
                        bit_value2 = 1  # dark grey
                    elif pixel_value < thresholds[2]:
                        bit_value1 = 1
                        bit_value2 = 0  # light grey
                    else:
                        bit_value1 = 1
                        bit_value2 = 1  # white
                    byte1 = byte1 | (bit_value1 << (7 - bit))
                    byte2 = byte2 | (bit_value2 << (7 - bit))
            bitmap1.append(byte1)
            bitmap2.append(byte2)
    return bitmap1, bitmap2

def save_bitmaps_to_file(bitmap1, bitmap2, file_path):
    with open(file_path, 'wb') as file:
        for byte in bitmap1:
            file.write(byte.to_bytes(1, 'big'))
        for byte in bitmap2:
            file.write(byte.to_bytes(1, 'big'))

def process_image(input_image_path, thresholds):
    image = Image.open(input_image_path)
    image = image.rotate(180)
    processed_image = resize_and_pad(image, 800, 480)
    bitmap1, bitmap2 = convert_to_grayscale_bitmaps(processed_image, thresholds)
    return bitmap1, bitmap2

# Additional code to process all JPEG images in the input folder
input_folder = "D:\\20250114 Photos For Epaper"
output_folder = "D:\\20250114 Photos For Epaper\\bin"
if not os.path.exists(output_folder):
    os.makedirs(output_folder)

image_files = [f for f in os.listdir(input_folder) if (f.lower().endswith(".jpg") or f.lower().endswith(".jpeg"))]

for idx, image_file in enumerate(image_files):
    input_image_path = os.path.join(input_folder, image_file)
    image = Image.open(input_image_path).convert('L')
    image_np = np.array(image)
    thresholds = calculate_thresholds(image_np)
    bitmap1, bitmap2 = process_image(input_image_path, thresholds)
    output_file_path = os.path.join(output_folder, f"image{idx + 1:03}.bin")
    save_bitmaps_to_file(bitmap1, bitmap2, output_file_path)
    print(f"Processed and saved {input_image_path} to {output_file_path}")
