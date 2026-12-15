# Real-time face detection in C++

This C++17 application detects faces in a live webcam feed or a video file using OpenCV and the YuNet model. The preview draws a green box around each detected face and displays its confidence score as a percentage. A bar above the image shows the current face count and the preview frame rate (FPS).

## Build and run on Windows

The Windows launcher requires a 64-bit system, Visual Studio Build Tools with the **Desktop development with C++** workload (MSVC x64 and the Windows SDK), PowerShell, and `curl.exe`. The project was tested with Visual Studio Build Tools 2022 and Windows SDK 10.0.26100.0.

Open PowerShell in the repository root, next to `start.cmd`. To build the application and run the included video of two people, enter:

```powershell
.\start.cmd --video examples\test.mp4
```

To use the default webcam, run:

```powershell
.\start.cmd
```

To use another video, pass its path after `--video`. Put paths containing spaces in quotes:

```powershell
.\start.cmd --video "C:\Videos\my recording.mp4"
```

Press **Esc** or **Q** in the preview window to stop. Video playback also ends when the application reaches the last frame.

The first run requires internet access. The launcher downloads OpenCV 4.10.0 and the YuNet model, verifies their SHA-256 checksums, and builds the application in the `build` directory. Later runs reuse the executable unless it is missing or `src/main.cpp` has been updated. For webcam input on Windows, the application first tries Windows Media Foundation and falls back to OpenCV if needed.

## Detection results

For each frame, YuNet returns bounding boxes and confidence scores. The detection threshold is 0.8. The preview shows each score as a percentage rounded to one decimal place. The application also appends a session to `detections.txt` in the project root and writes one tab-separated row per detected face.

The following rows come from frame 17 of the included test video. The column names match the log file.

| klatka | twarz | confidence | x | y | szerokosc | wysokosc |
|---:|---:|---:|---:|---:|---:|---:|
| 17 | 1 | 0.919814 | 655 | 711 | 181 | 198 |
| 17 | 2 | 0.852992 | 358 | 748 | 92 | 153 |

Both rows have the same frame number (`klatka`) because the detector found two faces in that frame. Their scores appear as **92.0%** and **85.3%** in the preview. The face number (`twarz`) is assigned within each frame and can change between frames. The coordinates `x` and `y` mark the top-left corner of the box. Its width (`szerokosc`) and height (`wysokosc`) are measured in pixels of the original frame.

To inspect the last ten lines after closing the preview, run:

```powershell
Get-Content .\detections.txt -Tail 10
```

## Project files

| Path | Purpose |
|---|---|
| `src/main.cpp` | Video capture, face detection, preview, and logging |
| `examples/test.mp4` | Sample video for testing without a webcam |
| `start.cmd` | Windows launcher that downloads dependencies, compiles the code, and runs the application |
| `CMakeLists.txt` | Alternative build configuration for systems with OpenCV 4.x development libraries (4.8 or later) |
| `.gitignore` | Excludes local build files and detection logs from version control |

## Authors and contributions

**Overall contribution:** equal.

- **Maja Dziedzic** — contributed to the development of the face detection application. Responsible for reviewing and uploading the README.
- **Nikola Ciołek** — configured the Windows build and tested face detection on a live webcam feed and a video of two people. Responsible for uploading the source code.

## Dependencies and model

- [OpenCV 4.10.0](https://github.com/opencv/opencv/releases/tag/4.10.0)
- [YuNet face detection model](https://huggingface.co/opencv/face_detection_yunet)
