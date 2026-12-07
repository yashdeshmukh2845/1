// ============================================================================
// Experiment 13 (Receiver): Reliable File Transfer (Script, Text, Audio, Video)
//                           over UDP Berkeley Sockets using Stop-and-Wait ARQ
// ============================================================================
// Listens on UDP port 8080 for custom-framed packets from sender.cpp:
//   - Packet types: 1 = START (filename), 2 = DATA (chunk), 3 = END, 4 = ACK
//   - Verifies MAGIC (123456) and exact byte length (sizeof(Header) + len).
//   - Accepts in-order DATA chunks (`seq == expectedSeq`), writes to
//     "received_<filename>" in binary mode, and acknowledges both new and
//     duplicate packets (`seq < expectedSeq`) so sender never deadlocks if an
//     ACK is lost on the wire.

#include <iostream>   // For console I/O (cout, endl)
#include <winsock2.h> // Windows Sockets API (socket, bind, recvfrom, sendto)
#include <ws2tcpip.h> // TCP/IP helpers
#include <fstream>    // For writing received binary files (ofstream)
#include <string>     // For std::string
#include <cstring>    // For memcpy()

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080        // UDP listening port
#define BUFFER_SIZE 1024 // Max payload bytes per packet
#define MAGIC 123456     // Protocol magic identifier

// Packed 11-byte header matching sender.cpp byte-for-byte
#pragma pack(push, 1)
struct Header
{
    unsigned int magic;
    unsigned char type;
    unsigned int seq;
    unsigned short len;
};
#pragma pack(pop)

// Packet types
// 1 = START
// 2 = DATA
// 3 = END
// 4 = ACK

// Helper: Constructs and sends an 11-byte ACK Header back to the sender
void sendACK(SOCKET sock, sockaddr_in &client,
             unsigned int seq)
{
    Header ack;

    ack.magic = htonl(MAGIC); // Convert integers to Network Byte Order (big-endian)
    ack.type = 4;
    ack.seq = htonl(seq);
    ack.len = htons(0);

    sendto(sock, (char*)&ack, sizeof(ack), 0,
           (sockaddr*)&client, sizeof(client));
}

int main()
{
    // Initialize Winsock v2.2
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    // Create IPv4 UDP socket (SOCK_DGRAM)
    SOCKET serverSocket = socket(AF_INET, SOCK_DGRAM, 0);

    if (serverSocket == INVALID_SOCKET)
    {
        cout << "Socket creation failed!";
        WSACleanup();
        return 1;
    }

    // Bind socket to port 8080 on all local interfaces (0.0.0.0)
    sockaddr_in server{}, client{};

    server.sin_family = AF_INET;
    server.sin_port = htons(PORT);
    server.sin_addr.s_addr = INADDR_ANY;

    if (bind(serverSocket, (sockaddr*)&server,
             sizeof(server)) == SOCKET_ERROR)
    {
        cout << "Bind failed!";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    cout << "UDP Receiver Started...\n";
    cout << "Waiting for files on port " << PORT << "...\n";

    char buffer[sizeof(Header) + BUFFER_SIZE];

    ofstream file;
    bool receiving = false;     // True while a file transfer is active
    unsigned int expectedSeq = 0; // Next expected DATA/END sequence number

    // Continuously listen for incoming files (handles multiple files in sequence)
    while (true)
    {
        int clientSize = sizeof(client);

        int bytes = recvfrom(serverSocket, buffer,
                             sizeof(buffer), 0,
                             (sockaddr*)&client, &clientSize);

        // Ignore packets smaller than a valid Header
        if (bytes < (int)sizeof(Header))
            continue;

        Header h;
        memcpy(&h, buffer, sizeof(Header));

        // Convert multi-byte header fields from Network Byte Order back to Host Byte Order
        unsigned int magic = ntohl(h.magic);
        unsigned int seq = ntohl(h.seq);
        unsigned short len = ntohs(h.len);

        // Validate magic signature and exact packet size
        if (magic != MAGIC ||
            bytes != (int)(sizeof(Header) + len))
            continue;

        char *data = buffer + sizeof(Header);

        // START packet (type == 1): opens output file and resets expectedSeq = 1
        if (h.type == 1 && len > 0)
        {
            if (file.is_open())
                file.close();

            string filename(data, len);

            // Remove directory components for safety (prevents path traversal)
            size_t pos = filename.find_last_of("/\\");
            if (pos != string::npos)
                filename = filename.substr(pos + 1);

            if (filename.empty() || filename == "." ||
                filename == "..")
            {
                continue;
            }

            file.open("received_" + filename,
                      ios::binary);

            if (!file.is_open())
            {
                cout << "Cannot create output file!\n";
                continue;
            }

            receiving = true;
            expectedSeq = 1;

            cout << "\nReceiving: " << filename << endl;
            sendACK(serverSocket, client, seq); // ACK START (seq = 0)
        }

        // DATA packet (type == 2): write in-order payload and send ACK
        else if (h.type == 2 && receiving)
        {
            if (seq == expectedSeq)
            {
                file.write(data, len);
                expectedSeq++;
            }

            // ACK both new and duplicate packets (seq < expectedSeq)
            if (seq < expectedSeq)
                sendACK(serverSocket, client, seq);
        }

        // END packet (type == 3): finalize file and send final ACK
        else if (h.type == 3 && receiving)
        {
            if (seq == expectedSeq)
            {
                file.close();
                receiving = false;

                cout << "File received successfully!\n";
            }

            if (seq <= expectedSeq)
                sendACK(serverSocket, client, seq);
        }
    }

    closesocket(serverSocket);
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
  Terminal 1 (Receiver - MUST be started first):
    .\receiver.exe

  Terminal 2 (Sender):
    .\sender.exe
  (Press Ctrl+C in Receiver terminal when finished.)

Wireshark Display Filter:
  udp.port == 8080


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
Receiver listens continuously and saves all 4 file types sent by sender.cpp:

--- Test Case 1: Script File (sample_script.py) ---
  Receiving: sample_script.py
  File received successfully!  -> Saves received_sample_script.py

--- Test Case 2: Text File (sample_text.txt) ---
  Receiving: sample_text.txt
  File received successfully!  -> Saves received_sample_text.txt

--- Test Case 3: Audio File (sample_audio.wav) ---
  Receiving: sample_audio.wav
  File received successfully!  -> Saves received_sample_audio.wav

--- Test Case 4: Video File (sample_video.mp4) ---
  Receiving: sample_video.mp4
  File received successfully!  -> Saves received_sample_video.mp4

--- Test Case 5: Duplicate Packet / Lost ACK Resilience ---
  If an ACK is lost and sender retransmits packet seq < expectedSeq, receiver
  does NOT re-write duplicate bytes to disk, and still re-sends ACK(seq) so
  the sender advances cleanly.


================================================================================
ALGORITHM
================================================================================
B. Receiver Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket (AF_INET, SOCK_DGRAM) using socket().
3. Bind the socket to INADDR_ANY and port 8080 using bind().
4. Initialize receiving = false and expectedSeq = 0.
5. Wait for incoming UDP datagrams using recvfrom().
6. Verify packet size >= sizeof(Header), extract Header fields with ntohl()/
   ntohs(), and confirm magic == MAGIC and bytes == sizeof(Header) + len.
7. Handle packet according to h.type:
   a. START (type == 1):
      - Sanitize the base filename, open "received_" + filename in binary mode,
        set receiving = true, expectedSeq = 1, and send ACK(seq).
   b. DATA (type == 2 and receiving):
      - If seq == expectedSeq, write payload bytes to the output file and
        increment expectedSeq.
      - If seq < expectedSeq (accepted or duplicate), send ACK(seq).
   c. END (type == 3 and receiving):
      - If seq == expectedSeq, close the file, set receiving = false, and print
        completion message.
      - If seq <= expectedSeq, send ACK(seq).
8. Repeat steps 5-7 continuously for all incoming files.
9. Close serverSocket and terminate Winsock using WSACleanup().
*/
