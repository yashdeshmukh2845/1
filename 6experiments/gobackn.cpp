// ============================================================================
// Experiment 6: Go-Back-N Sliding Window Protocol Simulation over UDP Sockets
// ============================================================================
// How Go-Back-N ARQ works:
//   - Sender maintains a sliding window [base, base + windowSize - 1] and can
//     transmit multiple unacknowledged frames continuously ("pipelining").
//   - Receiver ONLY accepts frames strictly in order (`seq == expected`),
//     discards any out-of-order frames, and sends CUMULATIVE ACKs ("ACK|<expected>")
//     meaning "I have received everything up to expected - 1; send expected next."
//   - If a frame is dropped/lost, Receiver discards subsequent frames and keeps
//     sending duplicate ACKs for the missing frame; Sender's select() timer
//     eventually times out and RETRANSMITS ALL unacknowledged frames from `base`
//     to `nextSeq - 1` ("Go Back N").

#include <iostream>   // For console I/O (cin, cout)
#include <winsock2.h> // Windows Sockets API (UDP socket, bind, select, sendto, recvfrom)
#include <string>     // For std::string and to_string()
#include <cstdio>     // For sscanf() packet parsing
#include <cstdlib>    // For exit()
#include <cstring>    // For strcmp()

// MSVC linker directive; with MinGW g++ pass -lws2_32 on the command line
#pragma comment(lib, "ws2_32.lib")

using namespace std;

#define PORT 8080        // Fixed UDP port used by Receiver
#define BUFFER_SIZE 1024 // Max frame buffer size in bytes

// ----------------------------------------------------------------------------
// Initializes Windows Sockets v2.2; exits immediately if Winsock fails to load.
// ----------------------------------------------------------------------------
void initializeWinsock() {
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        cout << "Winsock initialization failed!\n";
        exit(1);
    }
}

// ================= RECEIVER =================
// Listens on UDP port 8080, optionally simulates dropping ONE chosen frame once
// to trigger Go-Back-N timeout & retransmission, enforces strict in-order
// acceptance, and sends cumulative ACKs back to the sender.
void receiver() {

    // Create IPv4 UDP socket
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    // Prepare local address struct (listen on port 8080 on all interfaces)
    sockaddr_in server{}, client{};

    server.sin_family = AF_INET;
    server.sin_port = htons(PORT);
    server.sin_addr.s_addr = INADDR_ANY;

    if (sock == INVALID_SOCKET) {
        cout << "Socket creation failed!\n";
        return;
    }

    // Bind socket to port 8080 so sender can reach this receiver
    if (bind(sock, (sockaddr*)&server, sizeof(server))
        == SOCKET_ERROR) {
        cout << "Bind failed!\n";
        closesocket(sock);
        return;
    }

    int expected = 0; // Next strictly in-order frame sequence number expected
    int dropFrame;    // User-selected frame to drop once (-1 disables fault injection)

    cout << "\n========== RECEIVER ==========\n";

    cout << "Enter frame number to drop (-1 for none): ";
    cin >> dropFrame;

    bool dropped = false; // Ensures the chosen frame is only dropped on its 1st arrival

    cout << "\nWaiting for sender...\n";

    while (true) {

        char buffer[BUFFER_SIZE] = {0};

        int clientLen = sizeof(client);

        // Wait for an incoming UDP datagram from sender
        int bytes = recvfrom(
            sock, buffer, BUFFER_SIZE - 1, 0,
            (sockaddr*)&client, &clientLen
        );

        if (bytes == SOCKET_ERROR)
            continue;

        buffer[bytes] = '\0';

        // Check END message signaling all frames have been acknowledged
        if (strcmp(buffer, "END") == 0) {
            cout << "\nTransmission completed!\n";
            break;
        }

        char type[10] = {0};
        int seq;
        char payload[900] = {0};

        // Parse packet formatted as "DATA|<seq>|<payload>"
        if (sscanf(buffer, "%9[^|]|%d|%899[^\n]",
                   type, &seq, payload) != 3)
            continue;

        if (strcmp(type, "DATA") == 0) {

            cout << "\nReceived Frame: " << seq << endl;
            cout << "Data: " << payload << endl;

            // Simulate frame loss once without sending an ACK for it
            if (seq == dropFrame && !dropped) {

                cout << "Frame " << seq
                     << " intentionally dropped!\n";

                dropped = true;
                continue;
            }

            // Go-Back-N rule: ONLY accept if seq == expected
            if (seq == expected) {

                cout << "Frame accepted successfully!\n";

                expected++; // Advance expected sequence number
            }
            else {

                // Out-of-order frames are discarded (no receiver buffering in GBN)
                cout << "Out of order frame discarded!\n";
            }

            // Send cumulative ACK containing the next expected sequence number
            string ack = "ACK|" + to_string(expected);

            sendto(
                sock, ack.c_str(), (int)ack.length(), 0,
                (sockaddr*)&client, clientLen
            );

            cout << "ACK sent: " << expected << endl;
        }
    }

    closesocket(sock);
}

// ================= SENDER =================
// Reads receiver IP, frame count, window size, timeout, and frame data;
// pipelines frames inside [base, base+windowSize), waits for ACKs via select(),
// slides window on valid cumulative ACKs, and goes back to `base` on timeout.
void sender() {

    // Create IPv4 UDP socket
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET) {
        cout << "Socket creation failed!\n";
        return;
    }

    sockaddr_in receiverAddr{};

    receiverAddr.sin_family = AF_INET;
    receiverAddr.sin_port = htons(PORT);

    string ip;

    int totalFrames, windowSize, timeoutMs;

    cout << "\n========== SENDER ==========\n";

    cout << "Enter Receiver IP address: ";
    cin >> ip;

    receiverAddr.sin_addr.s_addr = inet_addr(ip.c_str());

    if (receiverAddr.sin_addr.s_addr == INADDR_NONE &&
        ip != "255.255.255.255") {

        cout << "Invalid IP address!\n";
        closesocket(sock);
        return;
    }

    cout << "Enter total number of frames: ";
    cin >> totalFrames;

    cout << "Enter window size: ";
    cin >> windowSize;

    cout << "Enter timeout (milliseconds): ";
    cin >> timeoutMs;

    // Validate window/frame/timeout parameters
    if (totalFrames <= 0 || windowSize <= 0 ||
        timeoutMs <= 0 || windowSize > totalFrames) {

        cout << "Invalid input!\n";
        closesocket(sock);
        return;
    }

    // Take individual frame data from user (up to 100 frames)
    string frames[100];

    if (totalFrames > 100) {
        cout << "Maximum 100 frames allowed!\n";
        closesocket(sock);
        return;
    }

    cin.ignore(); // Flush leftover newline before calling getline()

    cout << "\nEnter data for each frame:\n";

    for (int i = 0; i < totalFrames; i++) {

        cout << "Frame " << i << ": ";
        getline(cin, frames[i]);
    }

    int base = 0;    // Oldest unacknowledged frame sequence number
    int nextSeq = 0; // Next sequence number to transmit inside the window

    cout << "\n========== TRANSMISSION STARTED ==========\n";

    while (base < totalFrames) {

        // Send all unsent frames currently inside [base, base + windowSize)
        while (nextSeq < base + windowSize &&
               nextSeq < totalFrames) {

            string message =
                "DATA|" + to_string(nextSeq) +
                "|" + frames[nextSeq];

            sendto(
                sock, message.c_str(), (int)message.length(), 0,
                (sockaddr*)&receiverAddr,
                sizeof(receiverAddr)
            );

            cout << "\nSending Frame: " << nextSeq << endl;
            cout << "Data: " << frames[nextSeq] << endl;

            nextSeq++;
        }

        // Wait for ACK using select() with user-specified timeout
        fd_set readfds;

        FD_ZERO(&readfds);
        FD_SET(sock, &readfds);

        timeval tv;

        tv.tv_sec = timeoutMs / 1000;
        tv.tv_usec = (timeoutMs % 1000) * 1000;

        int activity = select(0, &readfds, NULL, NULL, &tv);

        // Timeout occurred (activity == 0): Go-Back-N retransmits [base .. nextSeq - 1]
        if (activity == 0) {

            cout << "\nTIMEOUT OCCURRED!\n";

            cout << "Retransmitting all unacknowledged frames...\n";

            for (int i = base; i < nextSeq; i++) {

                string message =
                    "DATA|" + to_string(i) +
                    "|" + frames[i];

                sendto(
                    sock, message.c_str(), (int)message.length(), 0,
                    (sockaddr*)&receiverAddr,
                    sizeof(receiverAddr)
                );

                cout << "Retransmitting Frame: " << i << endl;
            }

            continue;
        }

        if (activity == SOCKET_ERROR)
            continue;

        // Read the incoming ACK packet
        char buffer[BUFFER_SIZE] = {0};

        sockaddr_in ackSender{};
        int ackLen = sizeof(ackSender);

        int bytes = recvfrom(
            sock, buffer, BUFFER_SIZE - 1, 0,
            (sockaddr*)&ackSender, &ackLen
        );

        if (bytes == SOCKET_ERROR)
            continue;

        buffer[bytes] = '\0';

        int ackNo;

        // Parse cumulative "ACK|<ackNo>" (ackNo = next expected frame by receiver)
        if (sscanf(buffer, "ACK|%d", &ackNo) == 1) {

            cout << "\nReceived ACK: " << ackNo << endl;

            // Slide window forward if ackNo advances beyond current base
            if (ackNo > base && ackNo <= nextSeq) {

                base = ackNo;

                cout << "Sliding window updated!\n";
                cout << "New base: " << base << endl;
            }
            else {

                // Duplicate ACK (e.g., receiver keeps asking for a missing frame)
                cout << "Duplicate ACK received!\n";
            }
        }
    }

    // Send completion message so receiver breaks out of its loop cleanly
    string endMessage = "END";

    sendto(
        sock, endMessage.c_str(), (int)endMessage.length(), 0,
        (sockaddr*)&receiverAddr,
        sizeof(receiverAddr)
    );

    cout << "\n====================================\n";
    cout << "ALL FRAMES SENT SUCCESSFULLY!\n";
    cout << "====================================\n";

    closesocket(sock);
}

// ================= MAIN =================
// Lets user choose Sender (1) or Receiver (2) mode in two separate terminals.
int main() {

    initializeWinsock();

    int choice;

    cout << "\n====================================\n";
    cout << " GO-BACK-N SLIDING WINDOW PROTOCOL\n";
    cout << "====================================\n";

    cout << "1. Sender\n";
    cout << "2. Receiver\n";

    cout << "\nEnter your choice: ";
    cin >> choice;

    if (choice == 1) {
        sender();
    }
    else if (choice == 2) {
        receiver();
    }
    else {
        cout << "Invalid choice!\n";
    }

    WSACleanup();

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 6:
Write a program to simulate Go back N of Sliding Window Protocol in peer to peer
mode and demonstrate the packets captured traces using Wireshark Packet Analyzer
Tool for peer to peer mode.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile (Windows / MinGW g++):
  g++ gobackn.cpp -o gobackn.exe -lws2_32

Run (Open TWO terminals):
  Terminal 1 (Receiver - start first):
    .\gobackn.exe
    -> Choose: 2 (Receiver)
    -> Enter frame number to drop (-1 for none): 2

  Terminal 2 (Sender):
    .\gobackn.exe
    -> Choose: 1 (Sender)
    -> Enter Receiver IP address: 127.0.0.1

Wireshark Display Filter:
  udp.port == 8080


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Frame Drop Simulation (5 Frames, Window = 3, Drop Frame 2) ---
Receiver Input:
  Choice: 2
  Enter frame number to drop (-1 for none): 2

Sender Input:
  Choice: 1
  Enter Receiver IP address: 127.0.0.1
  Enter total number of frames: 5
  Enter window size: 3
  Enter timeout (milliseconds): 2000
  Frame 0: Alpha
  Frame 1: Beta
  Frame 2: Gamma
  Frame 3: Delta
  Frame 4: Epsilon

Expected Trace:
  1. Sender sends Frames 0, 1, 2 (window = 3).
  2. Receiver accepts Frame 0 -> ACK|1; accepts Frame 1 -> ACK|2;
     intentionally drops Frame 2 (no ACK sent for 2).
  3. Sender slides base to 1, sends Frame 3; slides base to 2, sends Frame 4.
  4. Receiver gets Frame 3 & Frame 4 out of order (expected = 2) -> discards both
     and sends duplicate ACK|2!
  5. Sender receives duplicate ACK|2, then times out after 2000 ms!
  6. Sender prints "TIMEOUT OCCURRED!" and retransmits Frames 2, 3, 4 (Go-Back-N!).
  7. Receiver accepts 2 -> ACK|3, accepts 3 -> ACK|4, accepts 4 -> ACK|5.
  8. Sender reaches base = 5, sends "END", and prints "ALL FRAMES SENT SUCCESSFULLY!".

--- Test Case 2: Lossless Transmission (dropFrame = -1) ---
  Receiver Input: dropFrame = -1
  Sender Input:   totalFrames = 4, windowSize = 2, timeoutMs = 1500
  -> All 4 frames accepted sequentially without any timeout or retransmission.

--- Test Case 3: Invalid Input Validation ---
  totalFrames = 4, windowSize = 6 (windowSize > totalFrames)
  -> Sender prints "Invalid input!" and exits safely.


================================================================================
ALGORITHM
================================================================================
A. Sender Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket using socket().
3. Read the receiver's IP address and configure port 8080.
4. Accept the following inputs from the user:
   - Total number of frames.
   - Window size.
   - Timeout duration (in milliseconds).
   - Data for each frame.
5. Initialize:
   - base = 0
   - nextSeq = 0
6. While base is less than the total number of frames, perform the following steps:
   a. Send frames using sendto() while nextSeq is less than base + windowSize
      and nextSeq is less than the total number of frames.
   b. Increment nextSeq after sending each frame.
   c. Wait for acknowledgement from the receiver using select().
   d. If timeout occurs:
      - Retransmit all unacknowledged frames starting from base up to
        nextSeq - 1.
      - Continue the transmission process.
   e. If an ACK is received, extract the acknowledgement number using sscanf().
   f. If the ACK number is greater than base and less than or equal to
      nextSeq, update base with the received ACK number.
   g. Slide the sending window forward.
7. Repeat until all frames are successfully acknowledged.
8. Send the END message to the receiver.
9. Close the socket and terminate Winsock using WSACleanup().

B. Receiver Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket using socket().
3. Bind the receiver socket to port 8080 using bind().
4. Initialize:
   - expected = 0
   - dropped = false
5. Accept the frame number to be deliberately dropped from the user.
6. Wait for incoming frames using recvfrom().
7. If the received message is END, terminate the receiving process.
8. Extract the frame type, sequence number and data using sscanf().
9. Check whether the received frame is the frame selected for deliberate dropping.
   - If yes, discard the frame and set dropped = true.
   - Otherwise, proceed to the next step.
10. Compare the received sequence number with expected.
    - If both are equal, accept the frame and increment expected.
    - Otherwise, discard the out-of-order frame.
11. Generate a cumulative acknowledgement containing the next expected sequence
    number.
12. Send the ACK to the sender using sendto().
13. Repeat steps 6-12 until the END message is received.
14. Close the socket and terminate Winsock.
*/
