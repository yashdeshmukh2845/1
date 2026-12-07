// ============================================================================
// Experiment 10 (Client): TCP Berkeley Sockets — Say Hello & File Transfer
// ============================================================================
// Client lifecycle in TCP Berkeley Sockets:
//   WSAStartup -> socket(SOCK_STREAM) -> connect (performs TCP 3-way handshake
//   SYN / SYN-ACK / ACK) -> menu-driven send/recv -> closesocket -> WSACleanup.

#include <iostream>   // For console I/O (cin, cout)
#include <winsock2.h> // Windows Sockets API (socket, connect, send, recv)
#include <ws2tcpip.h> // TCP/IP socket helpers
#include <fstream>    // For reading local file in binary mode (ifstream)
#include <string>     // For std::string and to_string()

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080        // Server's listening TCP port
#define BUFFER_SIZE 4096 // 4 KB chunk size for file upload

// Send all bytes (loops until the entire buffer has been written to the TCP socket)
bool sendAll(SOCKET s, const char* data, int length) {
    int sent = 0;

    while (sent < length) {
        int n = send(s, data + sent, length - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

// Receive a newline-terminated response line from the server
bool recvLine(SOCKET s, string& line) {
    line.clear();
    char ch;

    while (true) {
        int n = recv(s, &ch, 1, 0);

        if (n <= 0) return false;
        if (ch == '\n') break;

        line += ch;
        if (line.size() > 1024) return false;
    }
    return true;
}

int main() {
    WSADATA wsa;
    SOCKET clientSocket;
    sockaddr_in serverAddr{};

    // 1. Initialize Winsock v2.2
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed\n";
        return 1;
    }

    // 2. Create IPv4 TCP socket (SOCK_STREAM)
    clientSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (clientSocket == INVALID_SOCKET) {
        cout << "Socket creation failed\n";
        WSACleanup();
        return 1;
    }

    // 3. Enter server IP (use 127.0.0.1 on same machine, or server's LAN IP)
    string serverIP;

    cout << "Enter Server IP (127.0.0.1 for same PC): ";
    cin >> serverIP;

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT); // Network byte order port 8080

    unsigned long serverAddress = inet_addr(serverIP.c_str());
    if (serverAddress == INADDR_NONE) {
        cout << "Invalid IP address\n";
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }
    serverAddr.sin_addr.s_addr = serverAddress;

    // 4. Connect to server (triggers TCP 3-way handshake)
    if (connect(clientSocket, (sockaddr*)&serverAddr,
                sizeof(serverAddr)) == SOCKET_ERROR) {
        cout << "Connection failed\n";
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    cout << "\nConnected to server successfully!\n";

    int choice;
    string response;

    // Interactive menu loop for Hello chat (1), File transfer (2), or Exit (3)
    do {
        cout << "\n===== TCP CLIENT MENU =====\n";
        cout << "1. Say Hello\n";
        cout << "2. Send File\n";
        cout << "3. Exit\n";
        cout << "Enter choice: ";
        cin >> choice;

        if (choice == 1) {
            // Send message using "MSG <text>\n" protocol
            string message;
            cout << "Enter your message: ";
            getline(cin >> ws, message); // `cin >> ws` skips leading whitespace/newline

            string command = "MSG " + message + "\n";

            if (!sendAll(clientSocket, command.c_str(),
                         command.size())) {
                cout << "Sending failed\n";
                break;
            }

            // Receive server's reply line
            if (recvLine(clientSocket, response)) {
                cout << "Server reply: " << response << endl;
            } else {
                cout << "Server disconnected\n";
                break;
            }
        }

        else if (choice == 2) {
            string path;

            cout << "Enter file path: ";
            cin >> ws;
            getline(cin, path);

            // Open at end (`ios::ate`) so tellg() immediately gives total file size in bytes
            ifstream file(path, ios::binary | ios::ate);

            if (!file) {
                cout << "Cannot open file!\n";
                continue;
            }

            unsigned long long fileSize = file.tellg();
            file.seekg(0, ios::beg); // Rewind to start of file before reading chunks

            // Strip folder path and keep only base filename
            size_t separator = path.find_last_of("\\/");
            string filename = path.substr(
                separator == string::npos ? 0 : separator + 1);

            // Keep filename protocol simple: no spaces (server uses space-separated stringstream)
            if (filename.empty() ||
                filename.find(' ') != string::npos ||
                filename.find('\n') != string::npos) {
                cout << "Use a filename without spaces.\n";
                continue;
            }

            // Send file header ("FILE <filename> <fileSize>\n")
            string header = "FILE " + filename + " " +
                            to_string(fileSize) + "\n";

            if (!sendAll(clientSocket, header.c_str(),
                         header.size())) {
                cout << "Header sending failed\n";
                break;
            }

            // Send raw binary file contents in 4 KB chunks
            char buffer[BUFFER_SIZE];
            unsigned long long sent = 0;
            bool success = true;

            while (sent < fileSize) {
                file.read(buffer, BUFFER_SIZE);
                streamsize n = file.gcount();

                if (n <= 0 ||
                    !sendAll(clientSocket, buffer, (int)n)) {
                    success = false;
                    break;
                }

                sent += n;
            }

            file.close();

            if (!success || sent != fileSize) {
                cout << "File transfer failed\n";
                break;
            }

            // Receive confirmation ("OK File received successfully!")
            if (recvLine(clientSocket, response)) {
                cout << "Server response: " << response << endl;
            } else {
                cout << "No confirmation from server\n";
                break;
            }
        }

        else if (choice == 3) {
            // Inform server cleanly before closing socket
            string exitMsg = "EXIT\n";
            sendAll(clientSocket, exitMsg.c_str(), exitMsg.size());
            cout << "Disconnecting...\n";
        }

        else {
            cout << "Invalid choice!\n";
        }

    } while (choice != 3);

    // 5. Close socket and clean up Winsock
    closesocket(clientSocket);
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
--- Test Case 1: Say Hello (Choice 1) ---
Input:
  Enter Server IP (127.0.0.1 for same PC): 127.0.0.1
  Enter choice: 1
  Enter your message: Hello from Client!
Expected Output:
  Server reply: MSG Hello client! Message received.

--- Test Case 2: Valid File Transfer (Choice 2) ---
Input:
  Enter choice: 2
  Enter file path: ..\sample_text.txt
Expected Output:
  Server response: OK File received successfully!

--- Test Case 3: Invalid Path / Filename with Spaces / Exit ---
- Entering a nonexistent file path prints "Cannot open file!" and returns to menu.
- Entering a filename containing spaces prints "Use a filename without spaces."
- Choice 3 sends "EXIT\n", prints "Disconnecting...", and closes cleanly.


================================================================================
ALGORITHM
================================================================================
B. Client Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a TCP socket (AF_INET, SOCK_STREAM) using socket().
3. Read the server IP address from the user, validate it using inet_addr(),
   and set port 8080 in serverAddr.
4. Establish a TCP connection to the server using connect().
5. Display the interactive menu and repeat until choice == 3:
   a. If choice == 1 (Say Hello):
      - Read a message line from the user.
      - Send "MSG " + message + "\n" using sendAll().
      - Receive the server's reply using recvLine() and display it.
   b. If choice == 2 (Send File):
      - Read the file path and open it in binary mode; determine fileSize.
      - Extract the base filename and ensure it has no spaces.
      - Send the header "FILE " + filename + " " + fileSize + "\n" using
        sendAll().
      - Read the file in BUFFER_SIZE (4096-byte) chunks and send each chunk
        using sendAll() until all fileSize bytes are sent.
      - Receive confirmation from the server using recvLine() and display it.
   c. If choice == 3 (Exit):
      - Send "EXIT\n" to the server and exit the loop.
6. Close clientSocket using closesocket() and terminate Winsock using
   WSACleanup().
*/
