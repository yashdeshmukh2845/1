// ============================================================================
// Experiment 18 (Client): Multithreaded TCP Chat Client (Full-Duplex)
// ============================================================================
// Why multithreading is essential for chat:
//   If a single thread blocked on `getline(cin, message)`, it could never show
//   incoming messages from other users until you pressed Enter!
//   Therefore, this client splits work into TWO concurrent threads:
//     1. Worker thread (`receiveMessages`) : Blocks on recv() and prints replies.
//     2. Main thread (`sendMessages`)      : Blocks on getline(cin) and sends
//                                            "Client: <msg>" via sendAll().
//   Typing "exit" calls shutdown(SD_BOTH), causing recv() to return 0 so both
//   threads terminate cleanly.

#include <iostream>   // For console I/O (cin, cout, cerr, endl)
#include <winsock2.h> // Windows Sockets API (socket, connect, send, recv, shutdown)
#include <process.h>  // For _beginthreadex()
#include <string>     // For std::string

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080        // Server TCP port
#define BUFFER_SIZE 1024 // Max receive buffer size

SOCKET clientSocket; // Shared socket handle accessed by both send & receive threads

// Receive messages from server (runs in background worker thread)
unsigned __stdcall receiveMessages(void*)
{
    char buffer[BUFFER_SIZE];

    while (true)
    {
        int bytesReceived = recv(
            clientSocket, buffer, BUFFER_SIZE - 1, 0
        );

        // <= 0 occurs when server closes or local shutdown(SD_BOTH) is called
        if (bytesReceived <= 0)
        {
            cout << "\nDisconnected from server." << endl;
            break;
        }

        buffer[bytesReceived] = '\0';

        // Display incoming broadcast message and re-print prompt cleanly
        cout << "\n" << buffer << endl;
        cout << "Enter message: ";
        cout.flush();
    }

    return 0;
}

// Helper: Ensures the entire message buffer is written to the TCP socket
bool sendAll(const char* data, int length)
{
    int totalSent = 0;
    while (totalSent < length)
    {
        int sent = send(clientSocket, data + totalSent,
                        length - totalSent, 0);
        if (sent == SOCKET_ERROR || sent == 0)
            return false;
        totalSent += sent;
    }

    return true;
}

// Send messages to server (runs on main thread)
void sendMessages()
{
    string message;

    while (true)
    {
        getline(cin, message);

        if (message == "exit")
            break;

        if (!message.empty())
        {
            string fullMessage = "Client: " + message;

            if (!sendAll(fullMessage.c_str(),
                         (int)fullMessage.length()))
            {
                cerr << "Send failed: " << WSAGetLastError() << endl;
                break;
            }
        }

        cout << "Enter message: ";
    }

    // Half-close/full-close TCP stream so the receiver thread's recv() unblocks cleanly
    shutdown(clientSocket, SD_BOTH);
}

int main()
{
    WSADATA wsa;

    // Initialize Winsock v2.2
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        cerr << "Winsock initialization failed." << endl;
        return 1;
    }

    // Create IPv4 TCP socket (SOCK_STREAM)
    clientSocket = socket(
        AF_INET, SOCK_STREAM, 0
    );

    if (clientSocket == INVALID_SOCKET)
    {
        cerr << "Socket creation failed: "
             << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }

    // Configure server address (127.0.0.1:8080)
    sockaddr_in serverAddress{};

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(PORT);
    serverAddress.sin_addr.s_addr = inet_addr("127.0.0.1");

    // Connect to the multithreaded chat server
    if (connect(clientSocket,
                (sockaddr*)&serverAddress,
                sizeof(serverAddress)) == SOCKET_ERROR)
    {
        cerr << "Connection failed: " << WSAGetLastError() << endl;
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    cout << "Connected to chat server!" << endl;
    cout << "Type 'exit' to leave the chat." << endl;

    // Start background thread to listen for incoming messages simultaneously
    uintptr_t receiverThreadId = _beginthreadex(
        NULL, 0, receiveMessages, NULL, 0, NULL
    );
    if (receiverThreadId == 0)
    {
        cerr << "Could not start receiver thread." << endl;
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }
    HANDLE receiverThread = reinterpret_cast<HANDLE>(receiverThreadId);

    // Run sender loop on main thread
    cout << "Enter message: ";
    sendMessages();

    // Wait for receiver thread to exit before closing socket & cleaning up Winsock
    DWORD waitResult = WaitForSingleObject(receiverThread, INFINITE);
    if (waitResult == WAIT_FAILED)
        cerr << "Waiting for receiver thread failed: "
             << GetLastError() << endl;
    CloseHandle(receiverThread);

    closesocket(clientSocket);
    WSACleanup();

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 18:
Write a program using TCP Berkeley socket primitives for wired /wireless
network for Multithreaded chat. Demonstrate the packets captured traces using
Wireshark/Fiddler for traffic analysis tool in peer to peer mode.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile Both Files (Windows / MinGW g++):
  g++ server.cpp -o server.exe -lws2_32
  g++ client.cpp -o client.exe -lws2_32

Run (Open THREE terminals):
  Terminal 1 (Server - start first): .\server.exe
  Terminal 2 (Client 1):             .\client.exe
  Terminal 3 (Client 2):             .\client.exe

Wireshark Display Filter:
  tcp.port == 8080


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Full-Duplex Chatting ---
  Terminal 2 (Client 1) Input:
    Enter message: Hello! Is anyone online?
  Terminal 3 (Client 2) Output:
    Client: Hello! Is anyone online?
    Enter message:
  Terminal 3 (Client 2) Input:
    Yes! Receiving your TCP packets cleanly.
  Terminal 2 (Client 1) Output:
    Client: Yes! Receiving your TCP packets cleanly.

--- Test Case 2: Graceful Exit & Server Offline ---
  - Type "exit" -> shuts down socket, joins receiver thread, prints
    "Disconnected from server.", and exits with code 0.
  - Run .\client.exe when server is offline -> prints "Connection failed: 10061"
    and exits cleanly.


================================================================================
ALGORITHM
================================================================================
B. Client Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a TCP socket (AF_INET, SOCK_STREAM) using socket().
3. Configure serverAddress with 127.0.0.1 and port 8080.
4. Connect to the chat server using connect().
5. Start the receiver worker thread receiveMessages() via _beginthreadex().
6. In the main thread (sendMessages):
   a. Read a line of text from the user using getline().
   b. If the message is "exit", break out of the loop.
   c. If non-empty, prefix "Client: " and transmit all bytes via sendAll().
   d. Call shutdown(clientSocket, SD_BOTH) after exiting the loop.
7. In the receiveMessages() thread:
   a. Loop calling recv() on clientSocket.
   b. If bytesReceived <= 0, display disconnection message and exit thread.
   c. Null-terminate the buffer, print the incoming message, and refresh the
      input prompt.
8. Wait for receiveMessages() to terminate using WaitForSingleObject(), close
   handles and clientSocket, and call WSACleanup().
*/
