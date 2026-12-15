#include "../Source/VerifyModel.h"
#include <shlobj.h>
#include <urlmon.h>
#include <filesystem>
#include <fstream>

namespace fs = std::filesystem;
static const wchar_t *title = L"Chord Extractor - Basic Pitch 0.4.0";
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR args, int) {
    // /local is for unattended deployment from an existing, verified copy.
    bool local = std::string(args) == "/local";
    fs::path temp;
    try {
        wchar_t self[32768]{}, app[MAX_PATH]{};
        if (!GetModuleFileNameW(nullptr, self, 32768) ||
            FAILED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, app)))
            throw std::runtime_error("No se pudo localizar AppData.");
        auto source = fs::path(self).parent_path() / "nmp.onnx";
        auto folder = fs::path(app) / "ChordExtractor";
        bool download = !fs::exists(source);
        if (download && local)
            return 2;
        if (!local &&
            MessageBoxW(nullptr,
                        download ? L"Descargar nmp.onnx (230 KB) del repositorio oficial de Spotify en "
                                   L"GitHub e instalarlo para este usuario?\n\nBasic Pitch - Spotify AB. "
                                   L"Consulta la licencia y los avisos incluidos."
                                 : L"Instalar nmp.onnx desde esta carpeta para este usuario?",
                        title, MB_YESNO | MB_ICONQUESTION) != IDYES)
            return 1;
        fs::create_directories(folder);
        wchar_t name[MAX_PATH]{};
        if (!GetTempFileNameW(folder.c_str(), L"cep", 0, name))
            throw std::runtime_error("No se pudo crear el archivo temporal.");
        temp = name;
        if (download) {
            if (FAILED(URLDownloadToFileW(nullptr,
                                          L"https://raw.githubusercontent.com/spotify/basic-pitch/v0.4.0/"
                                          L"basic_pitch/saved_models/icassp_2022/nmp.onnx",
                                          temp.c_str(), 0, nullptr)))
                throw std::runtime_error("Descarga fallida. Usa la instalacion local.");
        } else
            fs::copy_file(source, temp, fs::copy_options::overwrite_existing);
        std::ifstream input(temp, std::ios::binary | std::ios::ate);
        std::vector<unsigned char> bytes(230444);
        if (!input || input.tellg() != 230444 || !input.seekg(0).read((char *)bytes.data(), bytes.size()))
            throw std::runtime_error("Archivo incompleto o incorrecto.");
        input.close();
        verifyBasicPitch(bytes);
        if (!MoveFileExW(temp.c_str(), (folder / "nmp.onnx").c_str(), MOVEFILE_REPLACE_EXISTING))
            throw std::runtime_error("No se pudo guardar el modelo.");
        if (!local)
            MessageBoxW(nullptr, L"Modelo verificado. Selecciona AI Notes y pulsa Analyze.", title, MB_OK);
        return 0;
    } catch (const std::exception &error) {
        std::error_code ec;
        if (!temp.empty())
            fs::remove(temp, ec);
        if (!local)
            MessageBoxA(nullptr, error.what(), "Chord Extractor", MB_ICONERROR);
        return 3;
    }
}
