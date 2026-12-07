// ============================================================================
// Experiment 13 (Sender): Reliable File Transfer (Script, Text, Audio, Video)
//                         over UDP Berkeley Sockets using Stop-and-Wait ARQ
// ============================================================================
// Why custom headers & ACKs are needed over UDP:
//   Unlike TCP, UDP is connectionless and unreliable (no built-in ordering,
//   no retransmissions, no stream boundaries). To transfer Script/Text/Audio/Video
//   files reliably over UDP, this program implements a custom Stop-and-Wait ARQ
//   protocol on top of UDP:
//     - Packed 11-byte binary Header: { magic(4B), type(1B), seq(4B), len(2B) }
//     - Packet types: 1 = START (filename), 2 = DATA (chunk), 3 = END, 4 = ACK
//     - Multi-byte integers converted with htonl()/htons() (Network Byte Order)
//     - 2-second receive timeout (SO_RCVTIMEO) with up to MAX_RETRIES (5) retries

#include <iostream>   // For console I/O (cin, cout)
#include <winsock2.h> // Windows Sockets API (socket, sendto, recvfrom, setsockopt)
#include <ws2tcpip.h> // TCP/IP definitions
#include <fstream>    // For reading files in binary mode (ifstream, ios::binary)
#include <string>     // For std::string, getline()
#include <cstring>    // For memcpy()
#include <vector>     // Included for container support

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080        // Receiver UDP listening port
#define BUFFER_SIZE 1024 // Payload chunk size per UDP packet (1 KB)
#define MAGIC 123456     // Magic number to filter out stray/unrelated UDP traffic
#define MAX_RETRIES 5    // Max send attempts per packet before declaring failure

// Disable struct padding so sizeof(Header) is exactly 4 + 1 + 4 + 2 = 11 bytes on wire
#pragma pack(push, 1)
struct Header
{
    unsigned int magic;   // Protocol identifier (MAGIC = 123456 in network byte order)
    unsigned char type;   // 1 = START, 2 = DATA, 3 = END, 4 = ACK
    unsigned int seq;     // Sequence number (0 for START, 1..N for DATA, N+1 for END)
    unsigned short len;   // Payload length in bytes (0..1024)
};
#pragma pack(pop)

// Create and send a packet, then wait for matching ACK (Stop-and-Wait ARQ)
bool sendPacket(SOCKET sock, sockaddr_in &server,
                unsigned char type, unsigned int seq,
                const char *data, unsigned short len)
{
    char packet[sizeof(Header) + BUFFER_SIZE];

    Header h;

    // Convert header fields from Host Byte Order (little-endian x86) to Network Byte Order (big-endian)
    h.magic = htonl(MAGIC);
    h.type = type;
    h.seq = htonl(seq);
    h.len = htons(len);

    // Serialize header followed immediately by `len` payload bytes
    memcpy(packet, &h, sizeof(Header));

    if (len > 0)
        memcpy(packet + sizeof(Header), data, len);

    int packetSize = sizeof(Header) + len;

    // Send and wait for ACK (up to MAX_RETRIES attempts on timeout)
    for (int attempt = 1; attempt <= MAX_RETRIES; attempt++)
    {
        sendto(sock, packet, packetSize, 0,
               (sockaddr*)&server, sizeof(server));

        cout << "Sent packet: Seq = " << seq
             << " Attempt = " << attempt << endl;

        char ackBuffer[sizeof(Header)];

        sockaddr_in from{};
        int fromSize = sizeof(from);

        // Wait up to 2 seconds (SO_RCVTIMEO) for an ACK Header from receiver
        int bytes = recvfrom(sock, ackBuffer,
                             sizeof(ackBuffer), 0,
                             (sockaddr*)&from, &fromSize);

        if (bytes == sizeof(Header))
        {
            Header ack;
            memcpy(&ack, ackBuffer, sizeof(Header));

            // Verify magic signature, ACK type (4), and matching sequence number
            if (ntohl(ack.magic) == MAGIC &&
                ack.type == 4 &&
                ntohl(ack.seq) == seq)
            {
                cout << "ACK received for packet "
                     << seq << endl;
                return true;
            }
        }

        cout << "Timeout! Retransmitting...\n";
    }

    cout << "Transmission failed for packet "
         << seq << endl;

    return false;
}

int main()
{
    // Initialize Winsock v2.2
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    // Create IPv4 UDP socket (SOCK_DGRAM)
    SOCKET clientSocket = socket(AF_INET, SOCK_DGRAM, 0);

    if (clientSocket == INVALID_SOCKET)
    {
        cout << "Socket creation failed!";
        WSACleanup();
        return 1;
    }

    // Set ACK timeout to 2 seconds (2000 ms) so recvfrom() unblocks if packet/ACK is lost
    DWORD timeout = 2000;

    setsockopt(clientSocket, SOL_SOCKET, SO_RCVTIMEO,
               (char*)&timeout, sizeof(timeout));

    sockaddr_in server{};

    server.sin_family = AF_INET;
    server.sin_port = htons(PORT);

    string ip;

    cout << "Enter receiver IP address: ";
    cin >> ip;

    unsigned long serverAddress = inet_addr(ip.c_str());
    if (serverAddress == INADDR_NONE)
    {
        cout << "Invalid IP address!";
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }
    server.sin_addr.s_addr = serverAddress;

    cin.ignore(); // Flush newline before interactive filepath loop

    // Allow sending multiple files (Script, Text, Audio, Video) in one session
    while (true)
    {
        string filepath;

        cout << "\nEnter file path (or type exit): ";
        getline(cin, filepath);

        if (filepath == "exit")
            break;

        // Strip surrounding quotes if user dragged-and-dropped path into terminal
        if (filepath.size() >= 2 &&
            filepath.front() == '"' &&
            filepath.back() == '"')
        {
            filepath = filepath.substr(1,
                                       filepath.size() - 2);
        }

        // Open file in binary mode so all bytes (including \0, \r, \n) are preserved
        ifstream file(filepath, ios::binary);

        if (!file.is_open())
        {
            cout << "Cannot open file!\n";
            continue;
        }

        // Extract base filename (e.g., "..\sample_video.mp4" -> "sample_video.mp4")
        size_t pos = filepath.find_last_of("/\\");

        string filename = (pos == string::npos)
                        ? filepath
                        : filepath.substr(pos + 1);

        if (filename.empty() || filename.size() > BUFFER_SIZE)
        {
            cout << "Invalid filename!\n";
            file.close();
            continue;
        }

        cout << "\nSending file: " << filename << endl;

        // START packet (type = 1, seq = 0, payload = filename)
        if (!sendPacket(clientSocket, server, 1, 0,
                        filename.c_str(),
                        (unsigned short)filename.size()))
        {
            file.close();
            continue;
        }

        char buffer[BUFFER_SIZE];

        unsigned int seq = 1; // Data chunks start at sequence number 1
        bool success = true;

        // Send file data in 1024-byte chunks (type = 2)
        while (file)
        {
            file.read(buffer, BUFFER_SIZE);

            int bytesRead = (int)file.gcount();

            if (bytesRead <= 0)
                break;

            if (!sendPacket(clientSocket, server, 2,
                            seq, buffer,
                            (unsigned short)bytesRead))
            {
                success = false;
                break;
            }

            seq++;
        }

        file.close();

        // END packet (type = 3, seq = final seq, len = 0)
        if (success)
        {
            success = sendPacket(clientSocket, server,
                                 3, seq, nullptr, 0);
        }

        if (success)
            cout << "\nFile transferred successfully!\n";
        else
            cout << "\nFile transfer failed!\n";
    }

    closesocket(clientSocket);
    WSACleanup();

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 13:
Write a program using UDP Berkeley Sockets for wired/wireless network to enable
file transfer (Script, Text, Audio and Video one file each) between two
machines. Demonstrate the packets captured traces using Wireshark/Fiddler for
traffic analysis tool in peer to peer mode.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile Both Files (Windows / MinGW g++):
  g++ receiver.cpp -o receiver.exe -lws2_32
  g++ sender.cpp -o sender.exe -lws2_32

Run (Open TWO terminals):
  Terminal 1 (Receiver - start first):
    .\receiver.exe

  Terminal 2 (Sender):
    .\sender.exe

Wireshark Display Filter:
  udp.port == 8080


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
Run all 4 required file categories in a single sender session:
  Enter receiver IP address: 127.0.0.1

--- Test Case 1: Script File ---
  Enter file path (or type exit): ..\sample_script.py
  -> Sends START (seq=0), DATA (seq=1), END (seq=2) -> "File transferred successfully!"

--- Test Case 2: Text File ---
  Enter file path (or type exit): ..\sample_text.txt
  -> Sends START (seq=0), DATA chunks, END -> "File transferred successfully!"

--- Test Case 3: Audio File ---
  Enter file path (or type exit): ..\sample_audio.wav
  -> Sends 176,444 bytes in 1024-byte UDP chunks -> "File transferred successfully!"

--- Test Case 4: Video File ---
  Enter file path (or type exit): ..\sample_video.mp4
  -> Sends 500,000 bytes in 1024-byte UDP chunks -> "File transferred successfully!"

--- Test Case 5: Error Cases & Exit ---
  - Invalid file path -> Prints "Cannot open file!" and prompts again.
  - Receiver offline -> After 5 attempts (2s timeout each), prints
    "Transmission failed for packet 0" and prompts for next file.
  - Enter "exit" -> Closes socket and terminates cleanly.


================================================================================
ALGORITHM
================================================================================
A. Sender Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket (AF_INET, SOCK_DGRAM) using socket().
3. Set a 2-second receive timeout (SO_RCVTIMEO = 2000 ms) on the socket using
   setsockopt().
4. Read the receiver IP address from the user, validate it with inet_addr(),
   and configure port 8080 in server.
5. Loop to read a file path from the user until "exit" is entered:
   a. Strip optional surrounding quotes and open the file in binary mode.
   b. Extract the base filename from the path.
   c. Send a START packet (type = 1, seq = 0, payload = filename) via
      sendPacket().
   d. Initialize seq = 1. While reading up to BUFFER_SIZE (1024) bytes from
      the file:
      - Send a DATA packet (type = 2, seq, payload = chunk) via sendPacket().
      - Increment seq.
   e. Close the file and send an END packet (type = 3, seq, len = 0) via
      sendPacket().
6. Inside sendPacket():
   a. Build the packed Header (magic, type, seq, len in network byte order)
      followed by the data payload.
   b. Repeat up to MAX_RETRIES (5) times:
      - Transmit the packet using sendto().
      - Wait for an ACK Header using recvfrom().
      - If a valid ACK arrives (magic == MAGIC, type == 4, ack.seq == seq),
        return true.
      - Otherwise, print timeout and retransmit.
   c. Return false if all retries fail.
7. Close clientSocket and terminate Winsock using WSACleanup().
*/
