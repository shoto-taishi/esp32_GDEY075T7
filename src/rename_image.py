import os

# Path to the folder containing the images
folder_path = r"D:/20250114 Photos For Epaper"

def rename_files_in_folder(folder):
    # Get all files in the folder
    files = [f for f in os.listdir(folder) if f.lower().endswith(('.jpg', '.jpeg'))]
    count = 1
    
    for file_name in files:
        # Create the new name with zero-padded numbering
        new_name = f"image_{count:03d}.jpg"
        count += 1
        
        # Full paths for renaming
        old_path = os.path.join(folder, file_name)
        new_path = os.path.join(folder, new_name)
        
        # Rename the file
        os.rename(old_path, new_path)
        print(f"Renamed: {file_name} -> {new_name}")

# Run the function
rename_files_in_folder(folder_path)
