// ============================================================================
// Experiment 12 (Server): TCP Berkeley Sockets — Audio & Video File Transfer
// ============================================================================
// Transfers large binary multimedia files (.wav, .mp3, .mp4, etc.) reliably
// over TCP using length-prefixed framing:
//   Header : "<filename>|<fileSize>\n"  (newline-delimited text header)
//   Body   : exact <fileSize> raw binary bytes streamed in 4096-byte chunks
// Saved locally as "received_<filename>".

#include <iostream>   // For console I/O (cout, endl)
#include <winsock2.h> // Windows Sockets API (socket, bind, listen, accept, recv)
#include <ws2tcpip.h> // TCP/IP definitions
#include <fstream>    // For binary file output (ofstream, ios::binary)
#include <string>     // For std::string, find(), substr(), stoull()
#include <cstdio>     // Standard C I/O

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080        // TCP port on which server listens
#define BUFFER_SIZE 4096 // 4 KB receive buffer per chunk

// Receive all requested bytes (loops until `size` bytes arrive or socket closes)
bool receiveAll(SOCKET sock, char* data, int size)
{
    int total = 0;

    while (total < size)
    {
        int n = recv(sock, data + total, size - total, 0);

        if (n <= 0)
            return false;

        total += n;
    }

    return true;
}

// Receive header until newline (1 byte at a time so binary file bytes aren't over-read)
bool receiveHeader(SOCKET sock, string& header)
{
    char ch;

    while (header.size() < 512)
    {
        int n = recv(sock, &ch, 1, 0);

        if (n <= 0)
            return false;

        if (ch == '\n')
            return true;

        header += ch;
    }

    return false;
}

int main()
{
    WSADATA wsa;
    SOCKET serverSocket, clientSocket;
    sockaddr_in server, client;

    // Initialize Winsock v2.2
    WSAStartup(MAKEWORD(2, 2), &wsa);

    // Create IPv4 TCP socket (SOCK_STREAM)
    serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket == INVALID_SOCKET)
    {
        cout << "Socket creation failed!";
        WSACleanup();
        return 1;
    }

    // Configure server address (all local interfaces, port 8080)
    server.sin_family = AF_INET;
    server.sin_port = htons(PORT);
    server.sin_addr.s_addr = INADDR_ANY;

    // Bind socket to port 8080
    if (bind(serverSocket, (sockaddr*)&server,
             sizeof(server)) == SOCKET_ERROR)
    {
        cout << "Bind failed!";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    // Listen for incoming TCP connection requests (queue up to 5)
    listen(serverSocket, 5);

    cout << "Server waiting for client..." << endl;

    int clientSize = sizeof(client);

    // Accept client connection (completes TCP 3-way handshake)
    clientSocket = accept(serverSocket,
                          (sockaddr*)&client,
                          &clientSize);

    if (clientSocket == INVALID_SOCKET)
    {
        cout << "Accept failed!";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    cout << "Client connected!" << endl;

    // Receive file information header: "<filename>|<fileSize>\n"
    string header;

    if (!receiveHeader(clientSocket, header))
    {
        cout << "Header reception failed!";
        closesocket(clientSocket);
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    // Split header at '|' separator into filename and file size
    size_t separator = header.find('|');

    if (separator == string::npos)
    {
        cout << "Invalid file header!";
        closesocket(clientSocket);
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    string filename = header.substr(0, separator);
    unsigned long long fileSize;

    try
    {
        fileSize = stoull(header.substr(separator + 1));
    }
    catch (...)
    {
        cout << "Invalid file size!";
        closesocket(clientSocket);
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    // Keep only the filename, not the sender's path (protects against path traversal)
    size_t pos = filename.find_last_of("/\\");
    if (pos != string::npos)
        filename = filename.substr(pos + 1);

    if (filename.empty() || filename == "." || filename == "..")
    {
        cout << "Invalid filename!";
        closesocket(clientSocket);
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    cout << "\nReceiving file: " << filename << endl;
    cout << "File size: " << fileSize << " bytes" << endl;

    // Create output file in binary mode (crucial for audio/video byte integrity)
    ofstream output("received_" + filename, ios::binary);

    if (!output)
    {
        cout << "Cannot create output file!";
        closesocket(clientSocket);
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    char buffer[BUFFER_SIZE];
    unsigned long long received = 0;

    // Receive file data in chunks until `received == fileSize`
    while (received < fileSize)
    {
        int remaining = (int)min(
            (unsigned long long)BUFFER_SIZE,
            fileSize - received
        );

        int bytes = recv(clientSocket, buffer, remaining, 0);

        if (bytes <= 0)
            break;

        output.write(buffer, bytes);
        received += bytes;
    }

    output.close();

    if (received == fileSize)
        cout << "\nFile received successfully!" << endl;
    else
        cout << "\nFile transfer incomplete!" << endl;

    cout << "Received: " << received << " bytes" << endl;

    // Close sockets and clean up Winsock
    closesocket(clientSocket);
    closesocket(serverSocket);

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
--- Test Case 1: Audio File Transfer (..\sample_audio.wav) ---
Client Input:
  Enter Server IP address: 127.0.0.1
  Enter audio/video file path: ..\sample_audio.wav
Expected Server Output:
  Client connected!
  Receiving file: sample_audio.wav
  File size: 176444 bytes
  File received successfully!
  Received: 176444 bytes
  (Saves received_sample_audio.wav in 12experiments/.)

--- Test Case 2: Video File Transfer (..\sample_video.mp4) ---
(Restart .\server.exe before running client again, since server handles 1 file per run.)
Client Input:
  Enter Server IP address: 127.0.0.1
  Enter audio/video file path: ..\sample_video.mp4
Expected Server Output:
  Receiving file: sample_video.mp4
  File size: 500000 bytes
  File received successfully!
  Received: 500000 bytes
  (Saves received_sample_video.mp4 in 12experiments/.)

--- Test Case 3: Malformed Header / Disconnected Client ---
  If client disconnects before sending full fileSize, server prints
  "File transfer incomplete!" and reports exact bytes received.


================================================================================
ALGORITHM
================================================================================
A. Server Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a TCP socket (AF_INET, SOCK_STREAM) using socket().
3. Configure server with AF_INET, INADDR_ANY, and port 8080.
4. Bind the socket using bind() and listen for connections using listen().
5. Accept an incoming client connection using accept().
6. Receive the newline-terminated header "<filename>|<fileSize>\n" byte by
   byte using receiveHeader().
7. Split the header at '|' to extract filename and parse fileSize using
   stoull().
8. Sanitize filename by stripping any directory paths and rejecting empty,
   ".", or ".." names.
9. Open "received_" + filename in binary write mode (ios::binary).
10. Initialize received = 0 and while received < fileSize:
    a. Read up to min(BUFFER_SIZE, fileSize - received) bytes via recv().
    b. If recv() returns <= 0, break out of the loop.
    c. Write received bytes to the output file and increment received.
11. Close the output file and compare received == fileSize to report success
    or incomplete transfer.
12. Close clientSocket and serverSocket, and terminate Winsock using
    WSACleanup().
*/
