// ============================================================================
// Experiment 17 (Client): Packet Format Traffic Generator (TCP & UDP Client)
//                       for Wireshark Analysis of Ethernet, IP, TCP, and UDP
// ============================================================================
// Connects to packet_analysis.exe on localhost (127.0.0.1) and performs:
//   1. A TCP exchange on port 8080 ("Hello TCP Server" <-> reply)
//   2. A UDP exchange on port 9090 ("Hello UDP Server" <-> reply)
// This generates clean TCP and UDP packet sequences for side-by-side header
// inspection inside Wireshark.

#include <iostream>   // For console I/O (cout, cerr, endl)
#include <winsock2.h> // Windows Sockets API (TCP & UDP socket calls)
#include <ws2tcpip.h> // TCP/IP definitions
#include <string>     // For std::string

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

int main()
{
    WSADATA wsa;
    // Initialize Winsock v2.2
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        cerr << "Winsock initialization failed." << endl;
        return 1;
    }

    // ------------------------------------------------------------------------
    // PART 1: TCP Communication (Port 8080 - Connection-Oriented)
    // Generates SYN -> SYN,ACK -> ACK -> PSH,ACK (Data) -> FIN,ACK in Wireshark
    // ------------------------------------------------------------------------
    SOCKET tcpSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (tcpSocket == INVALID_SOCKET)
    {
        cerr << "TCP socket creation failed: "
             << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }

    sockaddr_in server{};
    server.sin_family = AF_INET;
    server.sin_port = htons(8080);                     // Target TCP port 8080
    server.sin_addr.s_addr = inet_addr("127.0.0.1");   // Loopback IP

    // Perform TCP 3-way handshake with tcpServer thread
    if (connect(tcpSocket, (sockaddr*)&server,
                sizeof(server)) == SOCKET_ERROR)
    {
        cerr << "TCP connection failed: "
             << WSAGetLastError() << endl;
        closesocket(tcpSocket);
        WSACleanup();
        return 1;
    }

    string tcpMsg = "Hello TCP Server";

    if (send(tcpSocket, tcpMsg.c_str(),
             (int)tcpMsg.size(), 0) == SOCKET_ERROR)
    {
        cerr << "TCP send failed: " << WSAGetLastError() << endl;
        closesocket(tcpSocket);
        WSACleanup();
        return 1;
    }

    char buffer[1024] = {0};
    int received = recv(tcpSocket, buffer, sizeof(buffer) - 1, 0);
    if (received == SOCKET_ERROR)
    {
        cerr << "TCP receive failed: " << WSAGetLastError() << endl;
        closesocket(tcpSocket);
        WSACleanup();
        return 1;
    }

    cout << "TCP Server Reply: " << buffer << endl;

    closesocket(tcpSocket); // Triggers TCP FIN teardown

    // ------------------------------------------------------------------------
    // PART 2: UDP Communication (Port 9090 - Connectionless)
    // Generates just 2 raw UDP datagrams (request + reply) with 8-byte headers
    // ------------------------------------------------------------------------
    SOCKET udpSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if (udpSocket == INVALID_SOCKET)
    {
        cerr << "UDP socket creation failed: "
             << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }

    server.sin_port = htons(9090); // Reuse server sockaddr_in, update port to 9090

    string udpMsg = "Hello UDP Server";

    if (sendto(udpSocket, udpMsg.c_str(), (int)udpMsg.size(), 0,
               (sockaddr*)&server, sizeof(server)) == SOCKET_ERROR)
    {
        cerr << "UDP send failed: " << WSAGetLastError() << endl;
        closesocket(udpSocket);
        WSACleanup();
        return 1;
    }

    int len = sizeof(server);
    char udpBuffer[1024] = {0};

    int udpReceived = recvfrom(udpSocket, udpBuffer,
        sizeof(udpBuffer) - 1, 0, (sockaddr*)&server, &len);
    if (udpReceived == SOCKET_ERROR)
    {
        cerr << "UDP receive failed: " << WSAGetLastError() << endl;
        closesocket(udpSocket);
        WSACleanup();
        return 1;
    }

    cout << "UDP Server Reply: " << udpBuffer << endl;

    closesocket(udpSocket);

    WSACleanup();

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

Run (Open TWO terminals):
  Terminal 1 (Server - start first):
    .\server.exe

  Terminal 2 (Client):
    .\client.exe

Wireshark Display Filter:
  tcp.port == 8080 || udp.port == 9090


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Normal TCP + UDP Exchange ---
Run .\server.exe first, then run .\client.exe.
Expected Client Output:
  TCP Server Reply: TCP Response from Server
  UDP Server Reply: UDP Response from Server

--- Test Case 2: Server Not Running Error Case ---
Run .\client.exe without .\server.exe running:
  Expected Output: TCP connection failed: 10061 (WSAECONNREFUSED)


================================================================================
ALGORITHM
================================================================================
B. Client Algorithm (packet_client.cpp)
1. Start the program and initialize Winsock using WSAStartup().
2. TCP Communication Phase:
   a. Create a TCP socket (AF_INET, SOCK_STREAM) using socket().
   b. Configure server address to 127.0.0.1 and port 8080.
   c. Connect to the TCP server using connect().
   d. Send "Hello TCP Server" using send().
   e. Receive the reply using recv(), print it, and close tcpSocket.
3. UDP Communication Phase:
   a. Create a UDP socket (AF_INET, SOCK_DGRAM) using socket().
   b. Update server port to 9090.
   c. Send "Hello UDP Server" using sendto().
   d. Receive the reply using recvfrom(), print it, and close udpSocket.
4. Terminate Winsock using WSACleanup() and exit.
*/
