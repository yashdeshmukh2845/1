// ============================================================================
// Experiment 5 (Sender): One-Bit Sliding Window Protocol (Stop-and-Wait ARQ)
//                        over UDP Sockets
// ============================================================================
// In 1-Bit Sliding Window (also called Stop-and-Wait ARQ, window size = 1):
//   - Sequence numbers alternate strictly between 0 and 1 (1 bit: 0 -> 1 -> 0).
//   - Sender transmits 1 frame ("DATA|<seq>|<msg>") and STOPS to wait for
//     "ACK|<next_expected_seq>" where next_expected_seq = 1 - seq.
//   - If no valid ACK arrives within 2000 ms (SO_RCVTIMEO), sender retransmits
//     the same frame until the matching ACK arrives.

#include <iostream>   // For console I/O (cout, endl)
#include <winsock2.h> // Windows Sockets API (UDP socket, sendto, recvfrom, setsockopt)
#include <string>     // For std::string and to_string()
using namespace std;

// Hint for MSVC linker; MinGW g++ ignores this so pass -lws2_32 when compiling
#pragma comment(lib, "ws2_32.lib")

int main()
{
    // Step 1: Initialize Windows Sockets DLL (version 2.2) before any socket call
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);

    // Step 2: Create a connectionless IPv4 UDP socket (AF_INET + SOCK_DGRAM)
    SOCKET clientSocket = socket(AF_INET, SOCK_DGRAM, 0);

    // Step 3: Configure destination Receiver IP (127.0.0.1 loopback) and UDP port 5000
    sockaddr_in receiverAddr{};

    receiverAddr.sin_family = AF_INET;                    // IPv4 address family
    receiverAddr.sin_port = htons(5000);                  // Convert port 5000 to network byte order
    receiverAddr.sin_addr.s_addr = inet_addr("127.0.0.1"); // Target IPv4 address

    // Set timeout of 2 seconds (2000 ms) so recvfrom() does not block forever on lost ACK
    DWORD timeout = 2000;

    setsockopt(
        clientSocket, SOL_SOCKET, SO_RCVTIMEO,
        (char*)&timeout, sizeof(timeout)
    );

    // Predefined 5 application messages to transmit one frame at a time
    string messages[] = {
    "VIT Pune",
    "Computer Engineering",
    "Sliding Window",
    "Data Communication",
    "Good Bye"
};

    int totalFrames = 5;
    int seq = 0; // 1-bit alternating sequence number (0 or 1)

    // Step 4: Loop through all 5 frames (i increments ONLY after ACK is confirmed)
    for (int i = 0; i < totalFrames; )
    {
        // Format packet payload as "DATA|<seq>|<message>"
        string frame = "DATA|" + to_string(seq)
                       + "|" + messages[i];

        cout << "\nSending frame: " << frame << endl;

        bool acknowledged = false;

        // Retransmit the current frame until the receiver's matching ACK arrives
        while (!acknowledged)
        {
            // Transmit frame datagram to receiver
            sendto(
                clientSocket, frame.c_str(), frame.size(), 0,
                (sockaddr*)&receiverAddr, sizeof(receiverAddr)
            );

            cout << "Frame transmitted. Waiting for ACK...\n";

            char buffer[1024] = {0};
            sockaddr_in fromAddr{};
            int fromLen = sizeof(fromAddr);

            // Wait up to 2 seconds for an ACK packet from receiver
            int bytes = recvfrom(
                clientSocket, buffer, sizeof(buffer) - 1, 0,
                (sockaddr*)&fromAddr, &fromLen
            );

            // SOCKET_ERROR here typically means WSAETIMEDOUT (2-sec timer expired)
            if (bytes == SOCKET_ERROR)
            {
                cout << "Timeout! ACK not received.\n";
                cout << "Retransmitting frame...\n";
                continue; // Loop around and resend the exact same frame
            }

            buffer[bytes] = '\0'; // Null-terminate received ACK string

            string ack(buffer);

            cout << "ACK received: " << ack << endl;

            // Receiver sends cumulative ACK = next sequence number it expects (1 - seq)
            string expectedAck = "ACK|" + to_string(1 - seq);

            if (ack == expectedAck)
            {
                cout << "Frame successfully acknowledged.\n";

                acknowledged = true;
                seq = 1 - seq; // Toggle 1-bit sequence number: 0 -> 1 or 1 -> 0
                i++;           // Move to next message
            }
            else
            {
                // Duplicate or unexpected ACK: keep waiting/retrying
                cout << "Invalid ACK received. Waiting again.\n";
            }
        }
    }

    cout << "\nAll frames transmitted successfully!\n";

    // Step 5: Release socket handle and shut down Winsock
    closesocket(clientSocket);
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

Wireshark Display Filter:
  udp.port == 5000


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
Note: Sender automatically transmits 5 hardcoded frames ("VIT Pune",
      "Computer Engineering", "Sliding Window", "Data Communication", "Good Bye")
      with alternating 1-bit sequence numbers (0, 1, 0, 1, 0).
      Receiver intentionally drops the VERY FIRST ACK to demonstrate timeout
      and duplicate-frame handling!

--- Test Case 1: Simulated ACK Loss on Frame 0 (Timeout & Retransmission) ---
1. Sender sends:   DATA|0|VIT Pune
2. Receiver accepts Frame 0 (expectedSeq flips 0 -> 1), prints "Simulating ACK loss!"
   and does NOT send ACK|1.
3. Sender waits 2000 ms -> prints:
     Timeout! ACK not received.
     Retransmitting frame...
4. Sender resends: DATA|0|VIT Pune
5. Receiver detects seq (0) != expectedSeq (1) -> prints:
     Duplicate frame detected. Discarding data.
     Acknowledgement sent: ACK|1
6. Sender receives ACK|1 -> prints "Frame successfully acknowledged." and toggles seq=1.

--- Test Case 2: Normal In-Order Delivery for Remaining Frames (1..4) ---
- Frame 1: DATA|1|Computer Engineering -> ACK|0 -> Accepted
- Frame 2: DATA|0|Sliding Window       -> ACK|1 -> Accepted
- Frame 3: DATA|1|Data Communication   -> ACK|0 -> Accepted
- Frame 4: DATA|0|Good Bye             -> ACK|1 -> Accepted
Sender ends with:
  All frames transmitted successfully!


================================================================================
ALGORITHM
================================================================================
A. Sender Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket using socket().
3. Configure the receiver's IP address (127.0.0.1) and port (5000) in
   receiverAddr.
4. Set a 2-second receive timeout (SO_RCVTIMEO = 2000 ms) on the socket using
   setsockopt().
5. Initialize the 5 message frames, totalFrames = 5, frame index i = 0, and
   1-bit sequence number seq = 0.
6. While i < totalFrames:
   a. Construct the frame string as "DATA|" + seq + "|" + messages[i].
   b. Set acknowledged = false.
   c. While not acknowledged:
      - Transmit the frame to the receiver using sendto().
      - Wait for an ACK packet using recvfrom().
      - If recvfrom() times out (SOCKET_ERROR), print timeout message and
        retransmit the same frame.
      - Otherwise, compare the received ACK against expectedAck = "ACK|" + (1 - seq).
      - If it matches, set acknowledged = true, toggle seq = 1 - seq, and
        increment i.
      - If it does not match, ignore it and continue waiting/retrying.
7. Print completion message, close the socket with closesocket(), and
   terminate Winsock using WSACleanup().
*/
