// ============================================================================
// Experiment 17 (Server): Packet Format Traffic Generator (TCP & UDP Servers)
//                       for Wireshark Analysis of Ethernet, IP, TCP, and UDP
// ============================================================================
// Purpose:
//   Spawns TWO concurrent server threads using Windows CreateThread():
//     1. tcpServer() listening on TCP port 8080 (demonstrates TCP 3-way
//        handshake SYN/SYN-ACK/ACK, data PSH-ACK, and FIN teardown).
//     2. udpServer() listening on UDP port 9090 (demonstrates connectionless
//        8-byte UDP header and datagram exchange).
//   While packet_analysis.exe and packet_client.exe exchange messages, Wireshark
//   captures the frames so you can inspect all 4 headers:
//     Layer 2: Ethernet II | Layer 3: IPv4 | Layer 4: TCP (8080) & UDP (9090).

#include <iostream>   // For console I/O (cout, cerr, endl)
#include <winsock2.h> // Windows Sockets API (TCP + UDP socket calls)
#include <ws2tcpip.h> // TCP/IP helper definitions
#include <string>     // For std::string

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define TCP_PORT 8080 // Port for TCP packet capture demonstration
#define UDP_PORT 9090 // Port for UDP packet capture demonstration

// ----------------------------------------------------------------------------
// Thread 1: TCP Server (SOCK_STREAM on port 8080)
// Accepts one TCP client, receives a message, sends back a reply, and closes.
// ----------------------------------------------------------------------------
DWORD WINAPI tcpServer(LPVOID)
{
    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket == INVALID_SOCKET)
    {
        cerr << "TCP socket creation failed: "
             << WSAGetLastError() << endl;
        return 1;
    }

    sockaddr_in serverAddr{};
    sockaddr_in clientAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(TCP_PORT);
    serverAddr.sin_addr.s_addr = INADDR_ANY; // Listen on all interfaces

    if (bind(serverSocket, (sockaddr*)&serverAddr,
             sizeof(serverAddr)) == SOCKET_ERROR)
    {
        cerr << "TCP bind failed: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        return 1;
    }

    if (listen(serverSocket, 1) == SOCKET_ERROR)
    {
        cerr << "TCP listen failed: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        return 1;
    }

    cout << "TCP Server waiting..." << endl;

    int len = sizeof(clientAddr);
    // Blocks until client calls connect() (completing TCP 3-way handshake)
    SOCKET clientSocket = accept(serverSocket,
        (sockaddr*)&clientAddr, &len);

    if (clientSocket == INVALID_SOCKET)
    {
        cerr << "TCP accept failed: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        return 1;
    }

    char buffer[1025] = {};
    int bytes = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);

    if (bytes == SOCKET_ERROR)
    {
        cerr << "TCP receive failed: " << WSAGetLastError() << endl;
    }
    else if (bytes == 0)
    {
        cerr << "TCP client disconnected before sending data." << endl;
    }
    else
    {
        buffer[bytes] = '\0';
        cout << "TCP Received: " << buffer << endl;

        string reply = "TCP Response from Server";
        if (send(clientSocket, reply.c_str(),
                 (int)reply.size(), 0) == SOCKET_ERROR)
        {
            cerr << "TCP send failed: " << WSAGetLastError() << endl;
        }
    }

    closesocket(clientSocket);
    closesocket(serverSocket);
    return 0;
}

// ----------------------------------------------------------------------------
// Thread 2: UDP Server (SOCK_DGRAM on port 9090)
// Receives one UDP datagram without a handshake, prints it, and sends a reply.
// ----------------------------------------------------------------------------
DWORD WINAPI udpServer(LPVOID)
{
    SOCKET serverSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (serverSocket == INVALID_SOCKET)
    {
        cerr << "UDP socket creation failed: "
             << WSAGetLastError() << endl;
        return 1;
    }

    sockaddr_in serverAddr{};
    sockaddr_in clientAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(UDP_PORT);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket, (sockaddr*)&serverAddr,
             sizeof(serverAddr)) == SOCKET_ERROR)
    {
        cerr << "UDP bind failed: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        return 1;
    }

    cout << "UDP Server waiting..." << endl;

    char buffer[1025] = {};
    int len = sizeof(clientAddr);

    // Wait for a single UDP datagram (clientAddr captures sender's IP & port)
    int bytes = recvfrom(serverSocket, buffer, sizeof(buffer) - 1, 0,
        (sockaddr*)&clientAddr, &len);

    if (bytes == SOCKET_ERROR)
    {
        cerr << "UDP receive failed: " << WSAGetLastError() << endl;
        closesocket(serverSocket);
        return 1;
    }

    buffer[bytes] = '\0';
    cout << "UDP Received: " << buffer << endl;

    string reply = "UDP Response from Server";

    if (sendto(serverSocket, reply.c_str(), (int)reply.size(), 0,
               (sockaddr*)&clientAddr, len) == SOCKET_ERROR)
    {
        cerr << "UDP send failed: " << WSAGetLastError() << endl;
    }

    closesocket(serverSocket);
    return 0;
}

// ----------------------------------------------------------------------------
// Main Entry Point: Starts both TCP and UDP server threads and waits until
//                   both complete their exchanges with the client.
// ----------------------------------------------------------------------------
int main()
{
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        cerr << "Winsock initialization failed." << endl;
        return 1;
    }

    cout << "===== PACKET ANALYSIS PROGRAM =====" << endl;

    // Launch TCP and UDP servers concurrently using Win32 CreateThread()
    HANDLE threads[2];
    threads[0] = CreateThread(NULL, 0, tcpServer, NULL, 0, NULL);
    threads[1] = CreateThread(NULL, 0, udpServer, NULL, 0, NULL);

    if (threads[0] == NULL || threads[1] == NULL)
    {
        cerr << "Failed to start server threads: "
             << GetLastError() << endl;
        if (threads[0] != NULL)
            CloseHandle(threads[0]);
        if (threads[1] != NULL)
            CloseHandle(threads[1]);
        return 1;
    }

    cout << "\nServers started." << endl;
    cout << "Open another terminal and run the client." << endl;

    // Block until BOTH threads finish (TRUE = wait for all handles)
    DWORD waitResult = WaitForMultipleObjects(
        2, threads, TRUE, INFINITE);

    CloseHandle(threads[0]);
    CloseHandle(threads[1]);
    WSACleanup();

    if (waitResult == WAIT_FAILED)
    {
        cerr << "Waiting for server threads failed: "
             << GetLastError() << endl;
        return 1;
    }

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 17:
Write a program to analyze following packet formats captured through Wireshark
for wired Network. 1. Ethernet 2. IP 3. TCP 4. UDP


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile Both Files (Windows / MinGW g++):
  g++ packet_analysis.cpp -o server.exe -lws2_32
  g++ packet_client.cpp -o client.exe -lws2_32

Run (Open TWO terminals; start Wireshark BEFORE running client):
  Terminal 1 (Server - start first):
    .\server.exe

  Terminal 2 (Client):
    .\client.exe

Wireshark Capture & Display Filter:
  Interface: "Adapter for loopback traffic capture" (for 127.0.0.1) or
             "Ethernet" (for wired LAN between two PCs).
  Display Filter: tcp.port == 8080 || udp.port == 9090


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Full TCP + UDP Packet Generation ---
1. Start .\server.exe -> prints:
     ===== PACKET ANALYSIS PROGRAM =====
     Servers started.
     Open another terminal and run the client.
     TCP Server waiting...
     UDP Server waiting...
2. Run .\client.exe -> Server prints:
     TCP Received: Hello TCP Server
     UDP Received: Hello UDP Server
   Then server cleanly exits once both threads finish.

--- Test Case 2: Wireshark Header Fields to Inspect ---
  1. Ethernet II (Wired LAN): Destination MAC (6B), Source MAC (6B),
     EtherType = 0x0800 (IPv4).
  2. IPv4 Header (20B): Version=4, IHL=5, Total Length, TTL, Protocol
     (6 = TCP, 17 = UDP), Header Checksum, Source IP, Destination IP.
  3. TCP Header (20B+, port 8080): Source/Dest Port, Sequence Number,
     Ack Number, Flags (SYN, SYN-ACK, ACK, PSH-ACK, FIN-ACK), Window Size.
  4. UDP Header (8B, port 9090): Source Port, Dest Port (9090), Length, Checksum.


================================================================================
ALGORITHM
================================================================================
A. Server Algorithm (packet_analysis.cpp)
1. Start the program and initialize Winsock using WSAStartup().
2. Spawn two concurrent threads using CreateThread(): tcpServer and udpServer.
3. Wait for both threads to finish using WaitForMultipleObjects(), close
   handles, and call WSACleanup().
4. tcpServer Thread:
   a. Create a TCP socket (AF_INET, SOCK_STREAM), bind it to INADDR_ANY and
      port 8080, and call listen().
   b. Accept a client connection using accept().
   c. Receive the client's message using recv() and display it.
   d. Send "TCP Response from Server" using send().
   e. Close clientSocket and serverSocket.
5. udpServer Thread:
   a. Create a UDP socket (AF_INET, SOCK_DGRAM) and bind it to INADDR_ANY and
      port 9090.
   b. Receive a datagram from the client using recvfrom() and display it.
   c. Send "UDP Response from Server" back using sendto().
   d. Close serverSocket.
*/
