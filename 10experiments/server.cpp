// ============================================================================
// Experiment 10 (Server): TCP Berkeley Sockets — Say Hello & File Transfer
// ============================================================================
// TCP (Transmission Control Protocol) is connection-oriented and reliable:
//   Server lifecycle: WSAStartup -> socket(SOCK_STREAM) -> bind -> listen ->
//                     accept -> recv/send loop -> closesocket -> WSACleanup.
// Application-layer protocol defined here over the raw TCP byte stream:
//   - "MSG <text>\n"             : Client greeting/chat message -> Server replies
//   - "FILE <name> <size>\n"     : Followed by exact <size> raw binary bytes
//   - "EXIT\n"                   : Client cleanly closes session

#include <iostream>   // For console I/O (cout, endl)
#include <winsock2.h> // Core Windows Sockets API (socket, bind, listen, accept, recv, send)
#include <ws2tcpip.h> // Modern TCP/IP socket definitions
#include <fstream>    // For writing received binary file to disk (ofstream)
#include <string>     // For std::string
#include <sstream>    // For std::stringstream to parse "FILE <name> <size>"
#include <cstdint>    // For fixed-width integer types

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080        // TCP listening port
#define BUFFER_SIZE 4096 // 4 KB chunk buffer for streaming file bytes

// Send all bytes, even if send() sends only part of the data
// (TCP is a byte stream, so a single send() call is not guaranteed to push all bytes.)
bool sendAll(SOCKET s, const char* data, int length) {
    int sent = 0;

    while (sent < length) {
        int n = send(s, data + sent, length - sent, 0);
        if (n <= 0) return false; // Connection error or closed
        sent += n;
    }
    return true;
}

// Receive one newline-terminated command
// Reads 1 byte at a time until '\n' so we never accidentally consume bytes belonging
// to the raw binary file payload that immediately follows a "FILE ..." header!
bool recvLine(SOCKET s, string& line) {
    line.clear();
    char ch;

    while (true) {
        int n = recv(s, &ch, 1, 0);

        if (n <= 0) return false; // Disconnected or error
        if (ch == '\n') break;    // End of command line

        line += ch;
        if (line.size() > 1024) return false; // Guard against overly long/malformed headers
    }
    return true;
}

int main() {
    WSADATA wsa;
    SOCKET serverSocket, clientSocket;
    sockaddr_in serverAddr{}, clientAddr{};

    // 1. Initialize Winsock
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // 2. Create TCP socket (AF_INET = IPv4, SOCK_STREAM = reliable TCP byte stream)
    serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket == INVALID_SOCKET) {
        cout << "Socket creation failed\n";
        WSACleanup();
        return 1;
    }

    // 3. Configure server address (0.0.0.0:8080)
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);         // Convert host byte order to big-endian network order
    serverAddr.sin_addr.s_addr = INADDR_ANY;   // Listen on all local network interfaces

    // 4. Bind socket to port 8080
    if (bind(serverSocket, (sockaddr*)&serverAddr,
             sizeof(serverAddr)) == SOCKET_ERROR) {
        cout << "Bind failed\n";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    // 5. Listen for connections (backlog queue size = 5 pending clients)
    listen(serverSocket, 5);

    cout << "Server waiting on port " << PORT << "...\n";

    // 6. Accept client (blocks until a client calls connect() and completes 3-way handshake)
    int clientLen = sizeof(clientAddr);
    clientSocket = accept(serverSocket,
                          (sockaddr*)&clientAddr, &clientLen);

    if (clientSocket == INVALID_SOCKET) {
        cout << "Accept failed\n";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    cout << "Client connected!\n";

    cout << "Client IP: " << inet_ntoa(clientAddr.sin_addr) << endl;

    // 7. Communicate with client using line-based commands + binary payloads
    string command;

    while (recvLine(clientSocket, command)) {

        if (command == "EXIT") {
            cout << "Client disconnected.\n";
            break;
        }

        // HELLO / MESSAGE ("MSG <text>")
        if (command.substr(0, 4) == "MSG ") {
            string message = command.substr(4);

            cout << "\nClient says: " << message << endl;

            string reply = "MSG Hello client! Message received.\n";
            sendAll(clientSocket, reply.c_str(), reply.size());
        }

        // FILE TRANSFER ("FILE <filename> <fileSize>")
        else if (command.substr(0, 5) == "FILE ") {

            string filename;
            unsigned long long fileSize;

            stringstream ss(command.substr(5));
            ss >> filename >> fileSize;

            // Security & sanity check: prevent directory traversal ("..", "/", "\") & huge sizes
            if (filename.empty() || filename.find("..") != string::npos ||
                filename.find('/') != string::npos ||
                filename.find('\\') != string::npos ||
                fileSize > 1000000000ULL) {
                string error = "ERROR Invalid file header\n";
                sendAll(clientSocket, error.c_str(), error.size());
                continue;
            }

            // Save incoming file with "received_" prefix in binary mode (preserves PDFs/images/etc.)
            string outputName = "received_" + filename;
            ofstream file(outputName, ios::binary);

            if (!file) {
                string error = "ERROR Cannot create file\n";
                sendAll(clientSocket, error.c_str(), error.size());
                continue;
            }

            cout << "\nReceiving file: " << filename << endl;
            cout << "File size: " << fileSize << " bytes\n";

            char buffer[BUFFER_SIZE];
            unsigned long long received = 0;
            bool success = true;

            // Loop until exact `fileSize` bytes have been read from TCP stream
            while (received < fileSize) {
                int amount = (int)min(
                    (unsigned long long)BUFFER_SIZE,
                    fileSize - received
                );

                int n = recv(clientSocket, buffer, amount, 0);

                if (n <= 0) {
                    success = false;
                    break;
                }

                file.write(buffer, n);
                if (!file) {
                    success = false;
                    break;
                }

                received += n;
            }

            file.close();

            if (success) {
                cout << "File received successfully!\n";

                string reply = "OK File received successfully!\n";
                sendAll(clientSocket, reply.c_str(), reply.size());
            } else {
                cout << "File transfer failed.\n";
                break;
            }
        }
    }

    // 8. Close sockets and release Winsock
    closesocket(clientSocket);
    closesocket(serverSocket);
    WSACleanup();

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 10:
Write a program using TCP Berkeley socket primitives for wired /wireless
network for following. Demonstrate the packets captured traces using
Wireshark/Fiddler for traffic analysis tool in peer to peer mode.
  a. Say Hello to Each other
  b. File transfer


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
--- Test Case 1: Say Hello to Each Other (Option 1) ---
Client Input:
  Enter Server IP (127.0.0.1 for same PC): 127.0.0.1
  Enter choice: 1
  Enter your message: Hello Server! Testing TCP connection.
Expected Server Output:
  Client connected!
  Client IP: 127.0.0.1
  Client says: Hello Server! Testing TCP connection.
Expected Client Output:
  Server reply: MSG Hello client! Message received.

--- Test Case 2: File Transfer (Option 2) ---
Client Input:
  Enter choice: 2
  Enter file path: ..\sample_text.txt
  (Note: Filename must not contain spaces.)
Expected Server Output:
  Receiving file: sample_text.txt
  File size: 1305 bytes
  File received successfully!
  (Creates received_sample_text.txt in current directory.)
Expected Client Output:
  Server response: OK File received successfully!

--- Test Case 3: Clean Disconnect (Option 3) ---
Client Input:
  Enter choice: 3
Expected Server Output:
  Client disconnected.


================================================================================
ALGORITHM
================================================================================
A. Server Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a TCP socket (AF_INET, SOCK_STREAM) using socket().
3. Configure serverAddr with AF_INET, INADDR_ANY, and port 8080.
4. Bind the socket to serverAddr using bind() and listen for incoming
   connections using listen().
5. Accept a client connection using accept() and display the client's IP.
6. Loop while recvLine() reads newline-terminated commands from the client:
   a. If command == "EXIT", print disconnect notice and break out of the loop.
   b. If command starts with "MSG ":
      - Extract and display the client's message.
      - Send back "MSG Hello client! Message received.\n" using sendAll().
   c. If command starts with "FILE ":
      - Parse filename and fileSize using stringstream.
      - Validate filename (no path traversal) and size; send ERROR if invalid.
      - Open "received_" + filename in binary mode.
      - Repeatedly call recv() and write chunks to disk until fileSize bytes
        are received.
      - Close the file and send "OK File received successfully!\n" using
        sendAll().
7. Close clientSocket and serverSocket, and terminate Winsock using WSACleanup().
*/
