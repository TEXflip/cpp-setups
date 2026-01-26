#include <windows.h>
#include <filesystem>
#include <iostream>
#include <vector>
#include <string>
#include <algorithm>
#include <fstream>
#include <atomic>
#include <boost/json.hpp>

using namespace std;

static string to_utf8(const wstring& w) {
    if (w.empty()) return {};
    int size = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    string s(size, 0);
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), s.data(), size, nullptr, nullptr);
    return s;
}

struct Config {
    string ip = "0.0.0.0";
    int port = 8080;
};

class ConfigManager {
private:
    atomic<shared_ptr<const Config>> config;

public:
    ConfigManager(const string& filename, bool hot_reload = false) {
        load_file(filename);
        if (hot_reload) {
            thread([this, filename]() {
                this->hot_reload(filename);
            }).detach();
        }
    }

    void load_file(const string& filename) {
        if (!filesystem::exists(filename))
            throw runtime_error(filename + " does not exist");
        
        ifstream file(filename, ios::binary | ios::in);
        
        if (!file)
            throw runtime_error("Failed to open " + filename);
        
        string content((istreambuf_iterator<char>(file)), istreambuf_iterator<char>());

        
        boost::system::error_code error;
        boost::json::value value = boost::json::parse(
            content,
            error,
            boost::json::storage_ptr(),
            {
                .allow_comments = true,
                .allow_trailing_commas = true
            }
        );

        file.close();
        
        if (error) {
            cerr << "JSON parse: " << error.message() << "\n";
            return;
        }

        update(value);
    }

    void update(const boost::json::value& data) {
        shared_ptr<Config> new_config = make_shared<Config>();
        boost::json::object root = data.as_object();
        
        if (root.contains("ip") && root.at("ip").is_string())
            new_config->ip = root.at("ip").as_string().c_str();
        if (root.contains("port") && root.at("port").is_int64())
            new_config->port = static_cast<int>(root.at("port").as_int64());
        
        this->config.store(new_config, memory_order::release);
    }

    shared_ptr<const Config> get() {
        return this->config.load(memory_order::acquire);
    }

    void hot_reload(const string& filename) {    
        filesystem::path target(filename);
        auto dir = target.parent_path();
        if (dir.empty()) dir = filesystem::current_path();
        wstring dirw = dir.wstring();
        wstring target_name = target.filename().wstring();

        HANDLE dirHandle = CreateFileW(
            dirw.c_str(),
            FILE_LIST_DIRECTORY,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr,
            OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS,
            nullptr
        );

        if (dirHandle == INVALID_HANDLE_VALUE) {
            cerr << "CreateFileW failed: " << GetLastError() << "\n";
            exit(1);
        }

        const DWORD filter = FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_ATTRIBUTES |
                            FILE_NOTIFY_CHANGE_SIZE | FILE_NOTIFY_CHANGE_LAST_WRITE |
                            FILE_NOTIFY_CHANGE_CREATION | FILE_NOTIFY_CHANGE_SECURITY;

        vector<char> buffer(8192);
        DWORD bytesReturned = 0;

        while (true) {
            if (!ReadDirectoryChangesW(dirHandle, buffer.data(), (DWORD)buffer.size(), FALSE, filter, &bytesReturned, nullptr, nullptr)) {
                cerr << "ReadDirectoryChangesW failed: " << GetLastError() << "\n";
                break;
            }

            DWORD offset = 0;
            while (true) {
                FILE_NOTIFY_INFORMATION* fni = reinterpret_cast<FILE_NOTIFY_INFORMATION*>(buffer.data() + offset);
                wstring name(fni->FileName, fni->FileName + fni->FileNameLength / sizeof(WCHAR));

                if (name == target_name) {
                    switch (fni->Action) {
                        case FILE_ACTION_ADDED: break;
                        case FILE_ACTION_REMOVED: break;
                        case FILE_ACTION_MODIFIED:
                            load_file(filename);
                            break;
                        case FILE_ACTION_RENAMED_OLD_NAME:
                            cerr << "Config file renamed!\n";
                            break;
                        case FILE_ACTION_RENAMED_NEW_NAME:
                            cerr << "Config file renamed!\n";
                            break;
                    }
                }

                if (fni->NextEntryOffset == 0) break;
                offset += fni->NextEntryOffset;
            }
        }

        CloseHandle(dirHandle);
    }
};

int main(int argc, char** argv) {
    ConfigManager configManager("config.json", true);

    cout << "Initial Config: IP = " << configManager.get()->ip << ", Port = " << configManager.get()->port << "\n";

    // Keep the main thread alive to allow hot-reloading
    while (true) {
        this_thread::sleep_for(chrono::seconds(1));
        cout << "Current Config: IP = " << configManager.get()->ip << ", Port = " << configManager.get()->port << "\n";
    }

    return 0;
}