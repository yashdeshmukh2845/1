// ============================================================================
// Experiment 5 (Receiver): One-Bit Sliding Window Protocol (Stop-and-Wait ARQ)
//                          over UDP Sockets
// ============================================================================
// How the Receiver works:
//   - Listens on UDP port 5000 for frames formatted as "DATA|<seq>|<message>".
//   - Maintains `expectedSeq` (alternating 0 and 1).
//   - If incoming `seq == expectedSeq`: accepts new data and flips expectedSeq
//     (0 -> 1 or 1 -> 0).
//   - If incoming `seq != expectedSeq`: it is a duplicate frame (caused by a lost
//     ACK earlier), so receiver discards the duplicate payload.
//   - Always replies with "ACK|<expectedSeq>" (except on the very first packet,
//     where `dropFirstAck` intentionally drops the ACK once to prove ARQ
//     timeout & retransmission work!).

#include <iostream>   // For console I/O (cout, endl)
#include <winsock2.h> // Windows Sockets API (socket, bind, recvfrom, sendto)
#include <string>     // For std::string, find(), substr(), stoi()
using namespace std;

// Hint for MSVC linker; MinGW g++ requires `-lws2_32` flag on command line
#pragma comment(lib, "ws2_32.lib")

int main()
{
    // Step 1: Initialize Windows Sockets API v2.2
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    // Step 2: Create an IPv4 UDP socket
    SOCKET serverSocket = socket(AF_INET, SOCK_DGRAM, 0);

    // Step 3: Bind socket to port 5000 on all local interfaces (INADDR_ANY = 0.0.0.0)
    sockaddr_in serverAddr{}, clientAddr{};

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(5000);         // Listening UDP port 5000
    serverAddr.sin_addr.s_addr = INADDR_ANY;   // Accept packets on loopback/LAN/Wi-Fi

    bind(serverSocket, (sockaddr*)&serverAddr,
         sizeof(serverAddr));

    cout << "Receiver is waiting for frames...\n";

    int expectedSeq = 0; // First expected 1-bit sequence number is 0

    // Simulate losing the first ACK so sender triggers a 2-second timeout and retransmits
    bool dropFirstAck = true;

    // Step 4: Continuously receive incoming frames from the sender
    while (true)
    {
        char buffer[1024] = {0};
        int clientLen = sizeof(clientAddr);

        // Block until a UDP packet arrives; clientAddr stores sender's IP & ephemeral port
        int bytes = recvfrom(
            serverSocket, buffer, sizeof(buffer) - 1, 0,
            (sockaddr*)&clientAddr, &clientLen
        );

        if (bytes == SOCKET_ERROR)
            continue;

        buffer[bytes] = '\0'; // Null-terminate incoming frame string

        string message(buffer);

        // Parse frame format "DATA|<seq>|<data>" by locating the two '|' separators
        size_t pos = message.find('|');
        size_t pos2 = message.find('|', pos + 1);

        if (pos == string::npos || pos2 == string::npos)
            continue; // Ignore malformed packets

        int seq = stoi(message.substr(pos + 1, pos2 - pos - 1));
        string data = message.substr(pos2 + 1);

        cout << "\nFrame received: " << message << endl;

        // Check if received sequence number matches what we are expecting
        if (seq == expectedSeq)
        {
            cout << "New frame accepted.\n";
            cout << "Data: " << data << endl;

            // Advance expected sequence number (0 -> 1 or 1 -> 0)
            expectedSeq = 1 - expectedSeq;
        }
        else
        {
            // Duplicate frame: sender timed out and resent because our ACK was lost
            cout << "Duplicate frame detected. Discarding data.\n";
        }

        // Build cumulative ACK requesting the next expected sequence number
        string ack = "ACK|" + to_string(expectedSeq);

        // Deliberate fault injection on the very first ACK to demonstrate ARQ recovery
        if (dropFirstAck)
        {
            cout << "Simulating ACK loss!\n";
            dropFirstAck = false; // Only drop once
            continue;
        }

        // Transmit ACK back to the sender
        sendto(
            serverSocket, ack.c_str(), ack.size(), 0,
            (sockaddr*)&clientAddr, clientLen
        );

        cout << "Acknowledgement sent: " << ack << endl;
    }

    // Cleanup (reached only if loop exits)
    closesocket(serverSocket);
    WSACleanup();

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 5:
Write a program to simulate One Bit ARQ of Sliding Window Protocol in peer to
peer mode and demonstrate the packets captured traces using Wireshark Packet
Analyzer Tool for peer to peer mode.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile Both Files (Windows / MinGW g++):
  g++ Receiver.cpp -o Receiver.exe -lws2_32
  g++ Sender.cpp -o Sender.exe -lws2_32

Run (Open TWO terminals):
  Terminal 1 (Receiver - MUST be started first):
    .\Receiver.exe

  Terminal 2 (Sender):
    .\Sender.exe
  (Press Ctrl+C in Receiver terminal after Sender finishes all 5 frames.)

Wireshark Display Filter:
  udp.port == 5000


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: First Frame Received -> Simulated ACK Drop -> Duplicate Handled ---
Expected Receiver Output when Sender runs:
  Receiver is waiting for frames...

  Frame received: DATA|0|VIT Pune
  New frame accepted.
  Data: VIT Pune
  Simulating ACK loss!

  (After 2 seconds, Sender retransmits Frame 0:)
  Frame received: DATA|0|VIT Pune
  Duplicate frame detected. Discarding data.
  Acknowledgement sent: ACK|1

--- Test Case 2: Subsequent Unique Frames Accepted In Order ---
  Frame received: DATA|1|Computer Engineering
  New frame accepted.
  Data: Computer Engineering
  Acknowledgement sent: ACK|0

  Frame received: DATA|0|Sliding Window
  New frame accepted.
  Data: Sliding Window
  Acknowledgement sent: ACK|1

  Frame received: DATA|1|Data Communication
  New frame accepted.
  Data: Data Communication
  Acknowledgement sent: ACK|0

  Frame received: DATA|0|Good Bye
  New frame accepted.
  Data: Good Bye
  Acknowledgement sent: ACK|1


================================================================================
ALGORITHM
================================================================================
B. Receiver Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket using socket().
3. Bind the receiver socket to port 5000 and INADDR_ANY using bind().
4. Initialize expectedSeq = 0 and dropFirstAck = true (to simulate one lost ACK).
5. Loop continuously to wait for incoming frames using recvfrom().
6. Parse the frame string "DATA|<seq>|<data>" to extract seq and data; ignore
   malformed packets.
7. Compare seq with expectedSeq:
   - If seq == expectedSeq, accept the new frame, display data, and flip
     expectedSeq = 1 - expectedSeq.
   - Otherwise, report a duplicate frame and discard the data without
     changing expectedSeq.
8. Form the acknowledgement message ack = "ACK|" + expectedSeq.
9. If dropFirstAck is true, simulate ACK loss by skipping sendto(), setting
   dropFirstAck = false, and continuing to the next iteration.
10. Otherwise, send ack back to the sender using sendto().
11. Repeat steps 5-10 continuously, then close the socket and terminate Winsock.
*/
