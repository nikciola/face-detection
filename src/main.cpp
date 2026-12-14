#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <cstring>
#include <opencv2/highgui.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/objdetect.hpp>
#include <opencv2/videoio.hpp>

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string>

#ifndef DEFAULT_MODEL_PATH
#define DEFAULT_MODEL_PATH "build/face_detection_yunet_2023mar.onnx"
#endif

constexpr char windowName[] = "Detekcja twarzy";
constexpr char logPath[] = "detections.txt";

constexpr float confidenceThreshold = 0.8f;
using Clock = std::chrono::steady_clock;

// Mierzymy tempo podglądu razem z odczytem obrazu i oczekiwaniem na kolejną klatkę.
class FrameRateMeter {
public:
    void update(Clock::time_point now) {
        ++framesInWindow;
        const std::chrono::duration<double> elapsed = now - windowStart;
        if (elapsed.count() >= 0.5) {
            fps = framesInWindow / elapsed.count();
            framesInWindow = 0;
            windowStart = now;
        }
    }

    double fps = 0.0;

private:
    Clock::time_point windowStart = Clock::now();
    int framesInWindow = 0;
};

void drawPreview(const cv::Mat& frame, int faceCount, double fps) {
    // Pasek nad obrazem nie zasłania twarzy. Log zachowuje oryginalne współrzędne.
    cv::Mat preview;
    cv::copyMakeBorder(frame, preview, 38, 0, 0, 0, cv::BORDER_CONSTANT,
                       cv::Scalar(30, 30, 30));
    const std::string fpsText = fps > 0 ? cv::format("%.1f", fps) : "--";
    const std::string status = "Twarze: " + std::to_string(faceCount) + "   FPS: " + fpsText;
    cv::putText(preview, status, {10, 26}, cv::FONT_HERSHEY_SIMPLEX, 0.65,
                cv::Scalar(255, 255, 255), 1, cv::LINE_AA);
    cv::imshow(windowName, preview);
}

int drawAndLogFaces(cv::Mat& frame, const cv::Mat& faces, int frameNumber,
                     std::ostream& log) {
    const cv::Scalar green(60, 230, 60);
    const cv::Rect imageBounds(0, 0, frame.cols, frame.rows);
    int faceCount = 0;
    for (int faceIndex = 0; faceIndex < faces.rows; ++faceIndex) {
        const float* face = faces.ptr<float>(faceIndex);
        const cv::Rect predictedBox(cvRound(face[0]), cvRound(face[1]),
                                    cvRound(face[2]), cvRound(face[3]));
        const cv::Rect box = predictedBox & imageBounds;
        if (box.empty()) continue;

        // Po ramce i pięciu parach współrzędnych YuNet podaje wynik detekcji.
        const float confidence = face[14];
        cv::rectangle(frame, box, green, 2);
        cv::putText(frame, cv::format("%.1f%%", confidence * 100),
                    {box.x, std::max(18, box.y - 5)}, cv::FONT_HERSHEY_SIMPLEX,
                    0.6, green, 2, cv::LINE_AA);
        ++faceCount;
        log << frameNumber << '\t' << faceCount << '\t' << confidence
            << '\t' << box.x << '\t' << box.y << '\t' << box.width
            << '\t' << box.height << '\n';
    }
    return faceCount;
}

#ifdef _MSC_VER
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>
#include <sstream>
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mf.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

using Microsoft::WRL::ComPtr;

void checkWindows(HRESULT result, const char* stage) {
    if (SUCCEEDED(result)) return;
    std::ostringstream message;
    message << stage << " / HRESULT 0x" << std::hex << std::uppercase
            << static_cast<unsigned long>(result);
    if (result == E_ACCESSDENIED) message << " (odmowa dostepu)";
    throw std::runtime_error(message.str());
}

// Bezpośredni odczyt przez Windows pozwala zachować kod błędu sterownika.
class WindowsCamera {
    bool initializedCom = false;
    bool initializedMedia = false;
    ComPtr<IMFMediaSource> source;
    ComPtr<IMFSourceReader> reader;
    static constexpr DWORD stream = MF_SOURCE_READER_FIRST_VIDEO_STREAM;

public:
    ~WindowsCamera() { close(); }

    void close() {
        reader.Reset();
        if (source) source->Shutdown();
        source.Reset();
        if (initializedMedia) MFShutdown();
        if (initializedCom) CoUninitialize();
        initializedMedia = false;
        initializedCom = false;
    }

    void open() {
        const HRESULT result = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (result != RPC_E_CHANGED_MODE) checkWindows(result, "COM");
        initializedCom = SUCCEEDED(result);
        checkWindows(MFStartup(MF_VERSION), "MFStartup");
        initializedMedia = true;
        ComPtr<IMFAttributes> options;
        checkWindows(MFCreateAttributes(&options, 2), "Opcje kamery");
        checkWindows(options->SetGUID(MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE,
                    MF_DEVSOURCE_ATTRIBUTE_SOURCE_TYPE_VIDCAP_GUID), "Typ kamery");
        IMFActivate** devices = nullptr;
        UINT32 count = 0;
        checkWindows(MFEnumDeviceSources(options.Get(), &devices, &count), "Lista kamer");
        ComPtr<IMFActivate> camera;
        if (count > 0) camera.Attach(devices[0]);
        for (UINT32 i = 1; i < count; ++i) devices[i]->Release();
        CoTaskMemFree(devices);
        if (!camera) throw std::runtime_error("Windows nie wykryl kamery w Media Foundation.");
        checkWindows(camera->ActivateObject(IID_PPV_ARGS(source.GetAddressOf())), "Aktywacja kamery");
        checkWindows(options->SetUINT32(MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE), "Konwersja");
        checkWindows(MFCreateSourceReaderFromMediaSource(source.Get(), options.Get(), &reader),
                     "Czytnik obrazu");
        ComPtr<IMFMediaType> format;
        checkWindows(MFCreateMediaType(&format), "Format");
        checkWindows(format->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Video), "Wideo");
        checkWindows(format->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32), "RGB32");
        checkWindows(reader->SetCurrentMediaType(stream, nullptr, format.Get()), "Format RGB32");
    }

    bool read(cv::Mat& frame) {
        ComPtr<IMFSample> sample;
        for (int attempt = 0; attempt < 10 && !sample; ++attempt) {
            DWORD flags = 0;
            checkWindows(reader->ReadSample(stream, 0, nullptr, &flags, nullptr, &sample), "Odczyt");
            if (flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM))
                throw std::runtime_error("Przerwany strumien kamery.");
        }
        if (!sample) throw std::runtime_error("Kamera nie wyslala obrazu.");
        ComPtr<IMFMediaType> format;
        checkWindows(reader->GetCurrentMediaType(stream, &format), "Format klatki");
        UINT32 width = 0, height = 0;
        checkWindows(MFGetAttributeSize(format.Get(), MF_MT_FRAME_SIZE, &width, &height), "Rozmiar");
        ComPtr<IMFMediaBuffer> buffer;
        checkWindows(sample->ConvertToContiguousBuffer(&buffer), "Bufor");
        cv::Mat pixels(height, width, CV_8UC4);
        ComPtr<IMF2DBuffer> image;
        if (SUCCEEDED(buffer.As(&image))) {
            // Lock2D wskazuje górny wiersz, również dla obrazów o ujemnym kroku.
            BYTE* row = nullptr;
            LONG pitch = 0;
            checkWindows(image->Lock2D(&row, &pitch), "Lock2D");
            for (int y = 0; y < pixels.rows; ++y) {
                std::memcpy(pixels.ptr(y), row + static_cast<long long>(y) * pitch, width * 4ULL);
            }
            checkWindows(image->Unlock2D(), "Unlock2D");
        } else {
            DWORD length = 0;
            checkWindows(buffer->GetCurrentLength(&length), "Dlugosc klatki");
            if (!width || !height || length != 4ULL * width * height)
                throw std::runtime_error("Nieobslugiwany rozmiar bufora RGB32.");
            BYTE* data = nullptr;
            checkWindows(buffer->Lock(&data, nullptr, nullptr), "Blokada bufora");
            std::memcpy(pixels.data, data, length);
            checkWindows(buffer->Unlock(), "Odblokowanie bufora");
            const LONG stride = static_cast<LONG>(MFGetAttributeUINT32(
                format.Get(), MF_MT_DEFAULT_STRIDE, static_cast<UINT32>(-4 * static_cast<int>(width))));
            if (stride < 0) cv::flip(pixels, pixels, 0);
        }
        cv::cvtColor(pixels, frame, cv::COLOR_BGRA2BGR);
        return true;
    }
};
#endif

int main(int argc, char** argv) {
    const std::string option = argc > 1 ? argv[1] : "";
    const bool useCamera = argc == 1;
    const bool useVideo = argc == 3 && option == "--video";
    if (!useCamera && !useVideo) {
        std::cerr << "Uzycie: face_detection [--video PLIK]\n";
        return argc == 2 && option == "--help" ? 0 : 1;
    }

    try {
        cv::VideoCapture capture;
        cv::Mat frame;
#ifdef _MSC_VER
        WindowsCamera camera;
        bool useNative = false;
#endif
        if (useCamera) {
#ifdef _MSC_VER
            try {
                camera.open();
                camera.read(frame);
                useNative = true;
                std::cout << "Kamera: Windows Media Foundation\n";
            } catch (const std::exception& error) {
                std::cerr << "Windows: " << error.what() << std::endl;
                std::ofstream("build/camera-status.txt") << error.what() << '\n';
                camera.close();
                if (!capture.open(0) || !capture.read(frame))
                    throw std::runtime_error("Brak obrazu. Szczegoly w build/camera-status.txt.");
            }
#else
            if (!capture.open(0) || !capture.read(frame))
                throw std::runtime_error("Brak obrazu z kamery.");
#endif
        } else if (!capture.open(argv[2]) || !capture.read(frame)) {
            throw std::runtime_error("Nie mozna odczytac filmu: " + std::string(argv[2]));
        }
        auto readNextFrame = [&]() {
#ifdef _MSC_VER
            if (useNative) return camera.read(frame);
#endif
            return capture.read(frame);
        };

        auto detector = cv::FaceDetectorYN::create(DEFAULT_MODEL_PATH, "",
                                                   frame.size(), confidenceThreshold);
        std::ofstream log;
        log.exceptions(std::ios::badbit | std::ios::failbit);
        log.open(logPath, std::ios::app);
        log << "# Nowa sesja\nklatka\ttwarz\tconfidence\tx\ty\tszerokosc\twysokosc\n"
            << std::fixed << std::setprecision(6);

        cv::namedWindow(windowName, cv::WINDOW_NORMAL);
        const double scale = std::min({1.0, 1100.0 / frame.cols, 640.0 / (frame.rows + 38)});
        cv::resizeWindow(windowName, cvRound(frame.cols * scale),
                         cvRound((frame.rows + 38) * scale));
        const double sourceFps = useVideo ? capture.get(cv::CAP_PROP_FPS) : 0.0;
        const double framePeriodMs = useVideo && sourceFps >= 1 ? 1000.0 / sourceFps : 0.0;
        FrameRateMeter meter;
        int frameNumber = 0;
        auto start = Clock::now();
        do {
            detector->setInputSize(frame.size());
            cv::Mat faces;
            detector->detect(frame, faces);
            ++frameNumber;
            const int faceCount = drawAndLogFaces(frame, faces, frameNumber, log);
            if (faceCount > 0) log.flush();
            drawPreview(frame, faceCount, meter.fps);

            const std::chrono::duration<double, std::milli> elapsed =
                Clock::now() - start;
            const int delayMs = std::max(1, cvRound(framePeriodMs - elapsed.count()));
            const int key = cv::waitKey(delayMs);
            start = Clock::now();
            meter.update(start);
            if (key == 27 || key == 'q' || key == 'Q' ||
                cv::getWindowProperty(windowName, cv::WND_PROP_VISIBLE) < 1) break;
        } while (readNextFrame());

        log.close();
        std::cout << "Przetworzone klatki: " << frameNumber << "\nLog: " << logPath << '\n';
    } catch (const std::exception& error) {
        std::cerr << "Blad: " << error.what() << '\n';
        return 1;
    }
    return 0;
}
