// Frant-Packer backend — single-buffer writer (alternative implementation).
//
// Functionally identical to packer.cpp, but allocates the entire padding
// region in one buffer and writes it in a single call rather than streaming
// it in chunks. Maintained separately as an alternative backend.
//
// Protocol (one command per line):
//   exe <path>     select the source executable
//   export <dir>   select the output directory
//   size <bytes>   set the number of padding bytes (1 .. 1 GB)
//   start          copy the executable and append the padding
//   stop           no-op acknowledgement
//   exit           terminate the backend

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <new>
#include <string>
#include <vector>

using namespace std;

namespace {

constexpr uint64_t MAX_PACK_SIZE = 1024ULL * 1024ULL * 1024ULL; // 1 GB

string   exeTarget;    // selected source executable
string   exportTarget; // selected output directory
uint64_t packSize = 0; // requested padding size, in bytes

// Returns the file-name component of a path.
string fileNameOf(const string& path) {
    size_t slash = path.find_last_of("\\/");
    return (slash == string::npos) ? path : path.substr(slash + 1);
}

// Joins a directory and a file name with a backslash.
string joinPath(string dir, const string& name) {
    if (!dir.empty() && dir.back() != '\\' && dir.back() != '/') {
        dir += '\\';
    }
    return dir + name;
}

// Verifies that an open file begins with a valid PE image.
bool isValidPe(fstream& file) {
    IMAGE_DOS_HEADER dos;
    file.seekg(0, ios::beg);
    file.read(reinterpret_cast<char*>(&dos), sizeof(dos));

    if (!file || dos.e_magic != IMAGE_DOS_SIGNATURE) {
        cout << "[ERR] INVALID DOS HEADER (MZ SIGNATURE MISSING)..." << endl;
        return false;
    }

    IMAGE_NT_HEADERS nt;
    file.seekg(dos.e_lfanew, ios::beg);
    file.read(reinterpret_cast<char*>(&nt), sizeof(nt));

    if (!file || nt.Signature != IMAGE_NT_SIGNATURE) {
        cout << "[ERR] INVALID PE FILE..." << endl;
        return false;
    }

    if (nt.FileHeader.NumberOfSections == 0) {
        cout << "[ERR] NO SECTIONS FOUND IN EXE..." << endl;
        return false;
    }

    return true;
}

// Validates the current selection before any file is touched.
bool validateSelection() {
    if (exeTarget.empty()) {
        cout << "[ERR] EXE HAS NOT BEEN SPECIFIED..." << endl;
        return false;
    }
    if (exportTarget.empty()) {
        cout << "[ERR] EXPORT LOCATION HAS NOT BEEN SPECIFIED..." << endl;
        return false;
    }
    if (packSize == 0) {
        cout << "[ERR] PACK SIZE HAS NOT BEEN SPECIFIED..." << endl;
        return false;
    }
    if (packSize > MAX_PACK_SIZE) {
        cout << "[ERR] PACK SIZE CANNOT EXCEED 1 GB..." << endl;
        return false;
    }
    return true;
}

// Appends packSize bytes to the end of the file in a single write.
bool appendPadding(fstream& file) {
    vector<uint8_t> buffer;
    try {
        buffer.assign(static_cast<size_t>(packSize), 0);
    } catch (const bad_alloc&) {
        cout << "[ERR] COULD NOT ALLOCATE " << packSize << " BYTES..." << endl;
        return false;
    }

    // Record the requested size at the start of the padding region.
    if (sizeof(packSize) <= buffer.size()) {
        memcpy(buffer.data(), &packSize, sizeof(packSize));
    }

    file.write(reinterpret_cast<const char*>(buffer.data()),
               static_cast<streamsize>(buffer.size()));

    if (!file) {
        cout << "[ERR] FAILED TO WRITE PACK DATA..." << endl;
        return false;
    }

    return true;
}

// Copies the selected executable and appends the padding bytes.
bool packExe() {
    if (!validateSelection()) {
        return false;
    }

    string destination = joinPath(exportTarget, fileNameOf(exeTarget));

    if (!CopyFileA(exeTarget.c_str(), destination.c_str(), FALSE)) {
        cout << "[ERR] COULD NOT COPY EXE..." << endl;
        cout << "[ERR] Windows error: " << GetLastError() << endl;
        return false;
    }

    cout << "[SUCCESS] EXE COPIED TO: " << destination << endl;
    cout << "Starting Packing bytes To: " << destination << endl;
    cout << "[INFO] Requested pack size: " << packSize << " bytes." << endl;

    fstream file(destination, ios::in | ios::out | ios::binary);
    if (!file.is_open()) {
        cerr << "[ERR] COULD NOT OPEN " << destination << endl;
        return false;
    }

    if (!isValidPe(file)) {
        return false;
    }

    file.clear();
    file.seekp(0, ios::end);
    if (!file) {
        cout << "[ERR] COULD NOT SEEK TO END OF FILE..." << endl;
        return false;
    }

    cout << "[SUCCESS] Ready to pack " << packSize << " bytes." << endl;

    if (!appendPadding(file)) {
        return false;
    }

    file.flush();
    file.close();

    cout << "[SUCCESS] WROTE " << packSize << " To " << destination << endl;
    return true;
}

// Parses and applies a "size <bytes>" command.
void setSize(const string& value) {
    try {
        packSize = stoull(value);
    } catch (...) {
        cout << "[ERR] Invalid size." << endl;
        packSize = 0;
        return;
    }

    if (packSize == 0) {
        cout << "[ERR] Pack size cannot be 0 bytes." << endl;
    } else if (packSize > MAX_PACK_SIZE) {
        cout << "[ERR] Maximum size is 1 GB." << endl;
        packSize = 0;
    } else {
        cout << "[SUCCESS] Size set to " << packSize << " bytes." << endl;
    }
}

} // namespace

int main() {
    string command;

    // Process commands from the GUI.
    while (getline(cin, command)) {
        if (command.rfind("exe ", 0) == 0) {
            exeTarget = command.substr(4);
            cout << "Selected EXE: " << exeTarget << endl;
        } else if (command.rfind("export ", 0) == 0) {
            exportTarget = command.substr(7);
            cout << "Export location: " << exportTarget << endl;
        } else if (command.rfind("size ", 0) == 0) {
            setSize(command.substr(5));
        } else if (command == "start") {
            packExe();
        } else if (command == "stop") {
            cout << "C++ backend stopped" << endl;
        } else if (command == "exit") {
            break;
        }
    }

    return 0;
}
