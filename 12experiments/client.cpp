// ============================================================================
// Experiment 12 (Client): TCP Berkeley Sockets — Audio & Video File Transfer
// ============================================================================
// Opens any binary multimedia file (.wav, .mp3, .mp4, etc.), sends a header
// "<filename>|<fileSize>\n" over TCP, and streams the entire binary payload in
// 4096-byte chunks until all bytes are transmitted.

#include <iostream>   // For console I/O (cin, cout)
#include <winsock2.h> // Windows Sockets API (socket, connect, send)
#include <ws2tcpip.h> // TCP/IP socket helpers
#include <fstream>    // For binary file reading (ifstream, ios::binary, ios::ate)
#include <string>     // For std::string, getline(), to_string()

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080        // Target TCP server port
#define BUFFER_SIZE 4096 // 4 KB chunk size per sendAll()

// Send all requested bytes (handles partial TCP send() calls safely)
bool sendAll(SOCKET sock, const char* data, int size)
{
    int total = 0;

    while (total < size)
    {
        int n = send(sock, data + total, size - total, 0);

        if (n == SOCKET_ERROR || n == 0)
            return false;

        total += n;
    }

    return true;
}

int main()
{
    WSADATA wsa;
    SOCKET clientSocket;
    sockaddr_in server{};

    // Initialize Winsock v2.2
    WSAStartup(MAKEWORD(2, 2), &wsa);

    // Create IPv4 TCP socket (SOCK_STREAM)
    clientSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (clientSocket == INVALID_SOCKET)
    {
        cout << "Socket creation failed!";
        WSACleanup();
        return 1;
    }

    // Enter server IP address (127.0.0.1 for local loopback test)
    string serverIP;

    cout << "Enter Server IP address: ";
    getline(cin, serverIP);

    server.sin_family = AF_INET;
    server.sin_port = htons(PORT); // Port 8080 in network byte order

    unsigned long serverAddress = inet_addr(serverIP.c_str());
    if (serverAddress == INADDR_NONE)
    {
        cout << "Invalid server IP!";
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }
    server.sin_addr.s_addr = serverAddress;

    // Connect to server (TCP 3-way handshake)
    if (connect(clientSocket, (sockaddr*)&server,
                sizeof(server)) == SOCKET_ERROR)
    {
        cout << "Connection failed!";
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    cout << "Connected to server!" << endl;

    // Enter audio or video file path (e.g., ..\sample_audio.wav or ..\sample_video.mp4)
    string path;

    cout << "Enter audio/video file path: ";
    getline(cin, path);

    // Open file in binary mode (`ios::ate` positions get-pointer at EOF to read size)
    ifstream file(path, ios::binary | ios::ate);

    if (!file)
    {
        cout << "Cannot open file!";
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    // Get exact file size in bytes, then rewind to start of file
    unsigned long long fileSize =
        (unsigned long long)file.tellg();

    file.seekg(0, ios::beg);

    // Extract base filename from full path
    size_t pos = path.find_last_of("/\\");

    string filename = (pos == string::npos)
                      ? path : path.substr(pos + 1);

    // Send filename and file size header: "<filename>|<fileSize>\n"
    string header = filename + "|" +
                    to_string(fileSize) + "\n";

    if (!sendAll(clientSocket, header.c_str(),
                 (int)header.size()))
    {
        cout << "Header sending failed!";
        file.close();
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    cout << "\nSending file: " << filename << endl;
    cout << "File size: " << fileSize << " bytes" << endl;

    char buffer[BUFFER_SIZE];
    unsigned long long sent = 0;

    // Send file data in 4096-byte binary chunks
    while (file)
    {
        file.read(buffer, BUFFER_SIZE);

        streamsize bytes = file.gcount();

        if (bytes <= 0)
            break;

        if (!sendAll(clientSocket, buffer, (int)bytes))
        {
            cout << "File sending failed!";
            break;
        }

        sent += bytes;
    }

    file.close();

    if (sent == fileSize)
        cout << "\nFile sent successfully!" << endl;
    else
        cout << "\nFile transfer incomplete!" << endl;

    cout << "Sent: " << sent << " bytes" << endl;

    // Close socket (sends TCP FIN) and release Winsock
    closesocket(clientSocket);

    WSACleanup();

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 12:
Write a program using TCP Berkeley socket primitives for wired /wireless
network for following. Demonstrate the packets captured traces using
Wireshark/Fiddler for traffic analysis tool in peer to peer mode.
  a. Audio file transfer
  b. Video file transfer


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile Both Files (Windows / MinGW g++):
  g++ server.cpp -o server.exe -lws2_32
  g++ client.cpp -o client.exe -lws2_32

Run (Open TWO terminals):
  Terminal 1 (Server - start first):
    .\server.exe

  Terminal 2 (Client):
    .\client.exe

Wireshark Display Filter:
  tcp.port == 8080


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Audio File Transfer ---
Input:
  Enter Server IP address: 127.0.0.1
  Enter audio/video file path: ..\sample_audio.wav
Expected Output:
  Connected to server!
  Sending file: sample_audio.wav
  File size: 176444 bytes
  File sent successfully!
  Sent: 176444 bytes

--- Test Case 2: Video File Transfer ---
(Ensure .\server.exe is restarted before sending the second file.)
Input:
  Enter Server IP address: 127.0.0.1
  Enter audio/video file path: ..\sample_video.mp4
Expected Output:
  Connected to server!
  Sending file: sample_video.mp4
  File size: 500000 bytes
  File sent successfully!
  Sent: 500000 bytes

--- Test Case 3: Error Handling Cases ---
- Invalid IP (e.g., "abc") -> Prints "Invalid server IP!" and exits.
- Missing file path -> Prints "Cannot open file!" and exits.
- Server not running -> Prints "Connection failed!" and exits.


================================================================================
ALGORITHM
================================================================================
B. Client Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a TCP socket (AF_INET, SOCK_STREAM) using socket().
3. Read the server IP address, validate it using inet_addr(), and set port
   8080 in server.
4. Connect to the server using connect().
5. Read the audio/video file path from the user and open it in binary mode
   (ios::binary | ios::ate).
6. Determine fileSize using tellg(), rewind to the beginning with seekg(0),
   and extract the base filename.
7. Send the header "<filename>|<fileSize>\n" using sendAll().
8. Loop while reading chunks of up to BUFFER_SIZE (4096 bytes) from the file:
   a. Transmit each chunk via sendAll().
   b. Add bytes transmitted to sent.
9. Close the file and report whether sent == fileSize (success or incomplete).
10. Close clientSocket using closesocket() and terminate Winsock using
    WSACleanup().
*/
