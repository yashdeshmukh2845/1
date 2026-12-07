// ============================================================================
// Experiment 18 (Server): Multithreaded TCP Chat Server (Broadcast Room)
// ============================================================================
// Architecture:
//   - Main thread runs an infinite accept() loop on TCP port 8080.
//   - Whenever a new client connects, main adds its SOCKET to the shared
//     `clients` vector (protected by a Windows CRITICAL_SECTION mutex via RAII
//     class `ClientLock`) and spawns a dedicated worker thread using
//     `_beginthreadex(..., handleClient, ...)`.
//   - Each worker thread loops on recv() for its assigned client and calls
//     `broadcastMessage()` to relay every message to all OTHER clients.

#include <iostream>   // For console I/O (cout, cerr, endl)
#include <winsock2.h> // Windows Sockets API (socket, bind, listen, accept, recv, send)
#include <ws2tcpip.h> // TCP/IP socket helpers
#include <process.h>  // For _beginthreadex() CRT-safe Win32 multithreading
#include <vector>     // For storing list of active connected client sockets
#include <algorithm>  // For std::remove() when erasing a disconnected client
#include <string>     // For std::string
#include <new>        // For std::nothrow

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080        // TCP chat server port
#define BUFFER_SIZE 1024 // Max chat message buffer size

vector<SOCKET> clients;       // Shared list of all currently connected client sockets
CRITICAL_SECTION clientMutex; // Mutual-exclusion lock guarding access to `clients`

// ----------------------------------------------------------------------------
// RAII Mutex Guard (Resource Acquisition Is Initialization):
// Automatically enters CRITICAL_SECTION on construction and leaves it when
// going out of scope, guaranteeing no deadlock even on early returns.
// ----------------------------------------------------------------------------
class ClientLock
{
public:
    explicit ClientLock(CRITICAL_SECTION& section) : section(section)
    {
        EnterCriticalSection(&section);
    }

    ~ClientLock()
    {
        LeaveCriticalSection(&section);
    }

    ClientLock(const ClientLock&) = delete;
    ClientLock& operator=(const ClientLock&) = delete;

private:
    CRITICAL_SECTION& section;
};

// Broadcast message to all connected clients except the sender itself
void broadcastMessage(string message, SOCKET sender)
{
    ClientLock lock(clientMutex); // Thread-safe lock while iterating over `clients`

    for (SOCKET client : clients)
    {
        if (client != sender)
        {
            send(client, message.c_str(),
                 (int)message.length(), 0);
        }
    }
}

// Worker thread function: handles one connected client from login until disconnect
unsigned __stdcall handleClient(void* parameter)
{
    // Take ownership of heap-allocated SOCKET passed from main() and free it immediately
    SOCKET clientSocket = *static_cast<SOCKET*>(parameter);
    delete static_cast<SOCKET*>(parameter);

    char buffer[BUFFER_SIZE];

    // Receive loop for this client
    while (true)
    {
        int bytesReceived = recv(
            clientSocket, buffer, BUFFER_SIZE - 1, 0
        );

        if (bytesReceived <= 0) // Client disconnected or connection error
            break;

        buffer[bytesReceived] = '\0';

        string message = buffer;

        cout << message << endl; // Log chat message on server console

        // Relay message to all other connected chat participants
        broadcastMessage(message, clientSocket);
    }

    // Remove disconnected client socket safely from shared `clients` vector
    {
        ClientLock lock(clientMutex);

        clients.erase(
            remove(clients.begin(), clients.end(),
                   clientSocket),
            clients.end()
        );
    }

    cout << "A client disconnected." << endl;

    closesocket(clientSocket);
    return 0;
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

    // Initialize CRITICAL_SECTION before any threads are created
    InitializeCriticalSection(&clientMutex);
    SOCKET serverSocket = socket(
        AF_INET, SOCK_STREAM, 0
    );

    if (serverSocket == INVALID_SOCKET)
    {
        cerr << "Socket creation failed: "
             << WSAGetLastError() << endl;
        DeleteCriticalSection(&clientMutex);
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddress{};

    serverAddress.sin_family = AF_INET;
    serverAddress.sin_port = htons(PORT);
    serverAddress.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket, (sockaddr*)&serverAddress,
             sizeof(serverAddress)) == SOCKET_ERROR)
    {
        cerr << "Bind failed: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        DeleteCriticalSection(&clientMutex);
        WSACleanup();
        return 1;
    }

    if (listen(serverSocket, 5) == SOCKET_ERROR)
    {
        cerr << "Listen failed: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        DeleteCriticalSection(&clientMutex);
        WSACleanup();
        return 1;
    }

    cout << "===== MULTITHREADED CHAT SERVER =====" << endl;
    cout << "Server listening on port " << PORT << endl;

    // Main accept() loop: continuously welcomes new chat clients
    while (true)
    {
        SOCKET clientSocket = accept(
            serverSocket, NULL, NULL
        );

        if (clientSocket == INVALID_SOCKET)
        {
            cerr << "Accept failed: " << WSAGetLastError() << endl;
            Sleep(1000);
            continue;
        }

        // Register new client in shared vector under mutex lock
        {
            ClientLock lock(clientMutex);
            clients.push_back(clientSocket);
        }

        cout << "New client connected!" << endl;

        // Allocate SOCKET copy on heap so each worker thread has its own independent copy
        SOCKET* clientArg = new (nothrow) SOCKET(clientSocket);
        if (clientArg == NULL)
        {
            cerr << "Could not allocate client thread data." << endl;
            {
                ClientLock lock(clientMutex);
                clients.erase(
                    remove(clients.begin(), clients.end(), clientSocket),
                    clients.end()
                );
            }
            closesocket(clientSocket);
            continue;
        }

        // Spawn dedicated worker thread for this client
        uintptr_t threadId = _beginthreadex(
            NULL, 0, handleClient, clientArg, 0, NULL
        );
        if (threadId == 0)
        {
            cerr << "Could not start client thread." << endl;
            delete clientArg;
            {
                ClientLock lock(clientMutex);
                clients.erase(
                    remove(clients.begin(), clients.end(), clientSocket),
                    clients.end()
                );
            }
            closesocket(clientSocket);
            continue;
        }

        // Close thread handle (thread continues running detached until client exits)
        CloseHandle(reinterpret_cast<HANDLE>(threadId));
    }

    closesocket(serverSocket);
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

Run (Open THREE terminals to see multi-client broadcast chat):
  Terminal 1 (Server - start first):
    .\server.exe

  Terminal 2 (Client 1):
    .\client.exe

  Terminal 3 (Client 2):
    .\client.exe

Wireshark Display Filter:
  tcp.port == 8080


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Multi-Client Bidirectional Broadcast ---
1. Start .\server.exe -> prints "Server listening on port 8080".
2. Start Client 1 & Client 2 -> Server prints "New client connected!" twice.
3. Client 1 types: Hello everyone!
   -> Server logs:     Client: Hello everyone!
   -> Client 2 prints: Client: Hello everyone!
   (Client 1 does NOT receive an echo of its own message.)
4. Client 2 types: Hi Client 1, loud and clear!
   -> Server logs:     Client: Hi Client 1, loud and clear!
   -> Client 1 prints: Client: Hi Client 1, loud and clear!

--- Test Case 2: Client Disconnect ---
  Client 1 types: exit
  -> Server logs: "A client disconnected."
  -> Client 2 remains connected and continues running without crashing.


================================================================================
ALGORITHM
================================================================================
A. Server Algorithm
1. Start the program, initialize Winsock using WSAStartup(), and initialize
   the CRITICAL_SECTION clientMutex.
2. Create a TCP socket (AF_INET, SOCK_STREAM), bind it to INADDR_ANY and port
   8080, and start listening with listen().
3. Loop indefinitely in the main thread:
   a. Accept an incoming client connection using accept().
   b. Acquire clientMutex and append clientSocket to the shared clients list.
   c. Spawn a new worker thread handleClient() via _beginthreadex(), passing
      clientSocket.
4. Inside each handleClient() thread:
   a. Loop continuously calling recv() on clientSocket.
   b. If bytesReceived <= 0, break out of the loop.
   c. Print the received message and call broadcastMessage() to send it to all
      sockets in clients except the sender (protected by ClientLock).
   d. Upon exit, acquire clientMutex, remove clientSocket from clients, and
      close clientSocket.
5. Close serverSocket and call WSACleanup() on shutdown.
*/
