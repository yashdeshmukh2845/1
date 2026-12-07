// ============================================================================
// Experiment 7: Selective Repeat Sliding Window Protocol Simulation over UDP
// ============================================================================
// Difference vs Go-Back-N:
//   - Go-Back-N discards out-of-order frames and resends the ENTIRE window.
//   - Selective Repeat BUFFERS out-of-order frames at the receiver, sends
//     INDIVIDUAL ACKs ("A|<seq>"), maintains a SEPARATE timer for each frame at
//     the sender, and retransmits ONLY the specific frame(s) that timed out!
// Packet formats used here:
//   - "C|<totalFrames>|<windowSize>" : Initial configuration from sender
//   - "D|<seq>|<data>"               : Data frame
//   - "A|<seq>"                      : Individual acknowledgement for frame seq
//   - "END"                          : End-of-transmission signal

#include <iostream>   // For console I/O (cin, cout)
#include <winsock2.h> // Windows Sockets API (UDP socket, bind, select, sendto, recvfrom)
#include <string>     // For std::string, substr(), stoi(), to_string()
#include <vector>     // For dynamic receiver buffer, received/acked flags, and timers
#include <chrono>     // For high-resolution per-frame timeout tracking

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 5000    // UDP port used for Selective Repeat communication
#define TIMEOUT 1000 // Per-frame retransmission timeout in milliseconds (1 second)

// ----------------------------------------------------------------------------
// RECEIVER ROLE:
//   Buffers any valid frame within [base, base + windowSize), sends an
//   individual ACK ("A|<seq>") for each received frame, and delivers buffered
//   frames in strict sequence order whenever `received[base]` becomes true.
// ----------------------------------------------------------------------------
void receiver()
{
    SOCKET sock;
    sockaddr_in serverAddr, clientAddr;
    int clientLen = sizeof(clientAddr);

    // Create IPv4 UDP socket
    sock = socket(AF_INET, SOCK_DGRAM, 0);

    // Configure local listening address on port 5000
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(PORT);
    serverAddr.sin_addr.s_addr = INADDR_ANY;

    if (bind(sock, (sockaddr*)&serverAddr,
             sizeof(serverAddr)) == SOCKET_ERROR)
    {
        cout << "Bind failed!\n";
        closesocket(sock);
        return;
    }

    // Receiver sliding-window state
    vector<bool> received; // Tracks which frames have already been buffered
    vector<string> buffer; // Out-of-order frame buffer so later frames aren't wasted

    int totalFrames = 0;
    int windowSize = 0;
    int base = 0;          // Lowest frame sequence number not yet delivered in order
    bool initialized = false;

    cout << "\n===== SELECTIVE REPEAT RECEIVER =====\n";
    cout << "Waiting for sender...\n";

    char msg[1024];

    while (true)
    {
        int n = recvfrom(sock, msg, sizeof(msg) - 1, 0,
                         (sockaddr*)&clientAddr, &clientLen);

        if (n <= 0)
            continue;

        msg[n] = '\0';
        string packet(msg);

        // Terminate receiver cleanly when sender transmits "END"
        if (packet == "END")
        {
            cout << "\nTransmission completed!\n";
            break;
        }

        // Receive configuration packet "C|<totalFrames>|<windowSize>"
        if (packet.substr(0, 2) == "C|")
        {
            size_t pos = packet.find('|', 2);

            totalFrames = stoi(packet.substr(2, pos - 2));
            windowSize = stoi(packet.substr(pos + 1));

            received.assign(totalFrames, false);
            buffer.resize(totalFrames);

            initialized = true;

            cout << "\nTotal Frames: " << totalFrames;
            cout << "\nWindow Size: " << windowSize << endl;

            continue;
        }

        // Ignore data packets until config has been received
        if (!initialized || packet.substr(0, 2) != "D|")
            continue;

        size_t pos = packet.find('|', 2);

        if (pos == string::npos)
            continue;

        int seq = stoi(packet.substr(2, pos - 2));
        string data = packet.substr(pos + 1);

        cout << "\nReceived Frame: " << seq << endl;

        if (seq >= 0 && seq < totalFrames)
        {
            // Accept and buffer any frame inside receiving window [base, base + windowSize)
            if (seq >= base && seq < base + windowSize)
            {
                if (!received[seq])
                {
                    received[seq] = true;
                    buffer[seq] = data;

                    cout << "Frame " << seq
                         << " accepted and buffered.\n";
                }
                else
                {
                    cout << "Duplicate Frame " << seq << endl;
                }
            }
            else if (seq < base)
            {
                // Already delivered earlier; sender might have missed our previous ACK
                cout << "Duplicate old frame received.\n";
            }
            else
            {
                cout << "Frame outside receiving window.\n";
            }

            // Send individual ACK (also re-ACK old frames < base so sender can slide)
            if (seq < base + windowSize)
            {
                string ack = "A|" + to_string(seq);

                sendto(sock, ack.c_str(), ack.length(), 0,
                       (sockaddr*)&clientAddr, clientLen);

                cout << "ACK " << seq << " sent.\n";
            }

            // Deliver contiguous buffered frames in correct order and slide receiver window
            while (base < totalFrames && received[base])
            {
                cout << "Delivered Frame " << base
                     << " : " << buffer[base] << endl;

                base++;
            }
        }
    }

    closesocket(sock);
}

// ----------------------------------------------------------------------------
// SENDER ROLE:
//   Sends config, pipelines frames in [base, base + windowSize), optionally
//   simulates dropping 1 chosen frame on its 1st send, tracks an individual
//   steady_clock timer per unacked frame, retransmits ONLY timed-out frames,
//   and slides `base` whenever the oldest frame(s) become ACKed.
// ----------------------------------------------------------------------------
void sender()
{
    SOCKET sock;
    sockaddr_in receiverAddr;

    // Create IPv4 UDP socket
    sock = socket(AF_INET, SOCK_DGRAM, 0);

    // Destination receiver address (localhost 127.0.0.1:5000)
    receiverAddr.sin_family = AF_INET;
    receiverAddr.sin_port = htons(PORT);
    receiverAddr.sin_addr.s_addr = inet_addr("127.0.0.1");

    int totalFrames, windowSize;

    cout << "\n===== SELECTIVE REPEAT SENDER =====\n";

    cout << "Enter total number of frames: ";
    cin >> totalFrames;

    cout << "Enter window size: ";
    cin >> windowSize;

    if (totalFrames <= 0 || windowSize <= 0 ||
        windowSize > 32768)
    {
        cout << "Invalid input!\n";
        closesocket(sock);
        return;
    }

    // Take frame data from user
    vector<string> frames(totalFrames);

    cin.ignore(); // Discard newline left by cin >> windowSize

    for (int i = 0; i < totalFrames; i++)
    {
        cout << "Enter data for Frame " << i << ": ";
        getline(cin, frames[i]);
    }

    // Ask whether to simulate frame loss (-1 = lossless)
    int lossFrame;

    cout << "\nEnter frame number to simulate loss"
         << " (-1 for no loss): ";
    cin >> lossFrame;

    if (lossFrame < -1 || lossFrame >= totalFrames)
    {
        cout << "Invalid frame number!\n";
        closesocket(sock);
        return;
    }

    // Send configuration to receiver so it allocates matching buffer/window
    string config = "C|" + to_string(totalFrames)
                    + "|" + to_string(windowSize);

    sendto(sock, config.c_str(), config.length(), 0,
           (sockaddr*)&receiverAddr, sizeof(receiverAddr));

    vector<bool> acked(totalFrames, false);   // Individual ACK status per frame
    vector<bool> dropped(totalFrames, false); // Tracks if simulated loss already happened

    // Individual send timestamp per frame so each frame has its own 1000 ms timer
    vector<chrono::steady_clock::time_point>
        timer(totalFrames);

    int base = 0;    // Oldest unacknowledged frame
    int nextSeq = 0; // Next unsent frame index

    // Lambda helper to send (or simulate dropping) a single frame and start its timer
    auto sendFrame = [&](int seq, bool retransmission)
    {
        // Simulate loss of first transmission only
        if (seq == lossFrame && !dropped[seq])
        {
            dropped[seq] = true;

            cout << "\nFrame " << seq
                 << " intentionally dropped!\n";

            timer[seq] = chrono::steady_clock::now(); // Timer still starts so it times out
            return;
        }

        string packet = "D|" + to_string(seq)
                        + "|" + frames[seq];

        sendto(sock, packet.c_str(), packet.length(), 0,
               (sockaddr*)&receiverAddr, sizeof(receiverAddr));

        if (retransmission)
            cout << "\nRetransmitting Frame " << seq << endl;
        else
            cout << "\nSending Frame " << seq << endl;

        timer[seq] = chrono::steady_clock::now(); // Reset timer for this frame
    };

    // Main Selective Repeat loop: continues until every frame is acknowledged
    while (base < totalFrames)
    {
        // Send any unsent frames within the window [base, base + windowSize)
        while (nextSeq < totalFrames &&
               nextSeq < base + windowSize)
        {
            sendFrame(nextSeq, false);
            nextSeq++;
        }

        // Poll socket for up to 200 ms using select() to collect incoming ACKs
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(sock, &readfds);

        timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 200000; // 200,000 us = 200 ms poll interval

        int ready = select(0, &readfds, NULL, NULL, &tv);

        if (ready > 0)
        {
            char msg[1024];
            sockaddr_in from;
            int fromLen = sizeof(from);

            int n = recvfrom(sock, msg, sizeof(msg) - 1,
                             0, (sockaddr*)&from, &fromLen);

            if (n > 0)
            {
                msg[n] = '\0';
                string ack(msg);

                // Parse individual ACK "A|<seq>"
                if (ack.substr(0, 2) == "A|")
                {
                    int seq = stoi(ack.substr(2));

                    if (seq >= base && seq < nextSeq &&
                        seq < totalFrames && !acked[seq])
                    {
                        acked[seq] = true; // Mark ONLY this frame as acknowledged

                        cout << "ACK " << seq
                             << " received.\n";
                    }
                }
            }
        }

        // Check individual frame timers; retransmit ONLY unacked frames that exceeded TIMEOUT
        auto now = chrono::steady_clock::now();

        for (int i = base; i < nextSeq; i++)
        {
            if (!acked[i])
            {
                auto elapsed =
                    chrono::duration_cast<chrono::milliseconds>(
                        now - timer[i]).count();

                if (elapsed >= TIMEOUT)
                {
                    cout << "Timeout for Frame "
                         << i << endl;

                    sendFrame(i, true); // Selective retransmission of frame i ONLY
                }
            }
        }

        // Slide sender window forward past all consecutively ACKed frames starting at base
        while (base < totalFrames && acked[base])
        {
            cout << "Window sliding. Frame "
                 << base << " acknowledged.\n";

            base++;
        }
    }

    // Signal receiver to terminate
    string endMsg = "END";

    sendto(sock, endMsg.c_str(), endMsg.length(), 0,
           (sockaddr*)&receiverAddr, sizeof(receiverAddr));

    cout << "\nAll frames transmitted successfully!\n";

    closesocket(sock);
}

// ----------------------------------------------------------------------------
// Main Entry Point: Launches receiver or sender based on CLI argument.
// ----------------------------------------------------------------------------
int main(int argc, char* argv[])
{
    WSADATA wsa;

    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        cout << "Winsock initialization failed!\n";
        return 1;
    }

    if (argc < 2)
    {
        cout << "Usage:\n";
        cout << "selective_repeat.exe receiver\n";
        cout << "selective_repeat.exe sender\n";
    }
    else
    {
        string mode = argv[1];

        if (mode == "receiver")
            receiver();
        else if (mode == "sender")
            sender();
        else
            cout << "Invalid mode!\n";
    }

    WSACleanup();
    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 7:
Write a program to simulate Selective Repeat Modes of Sliding Window Protocol in
peer to peer mode and demonstrate the packets captured traces using Wireshark
Packet Analyzer Tool for peer to peer mode.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile (Windows / MinGW g++):
  g++ selective_repeat.cpp -o selective_repeat.exe -lws2_32

Run (Open TWO terminals):
  Terminal 1 (Receiver - MUST be started first):
    .\selective_repeat.exe receiver

  Terminal 2 (Sender):
    .\selective_repeat.exe sender

Wireshark Display Filter:
  udp.port == 5000


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Frame Loss Simulation (5 Frames, Window = 3, Drop Frame 1) ---
Sender Input:
  Enter total number of frames: 5
  Enter window size: 3
  Enter data for Frame 0: PacketZero
  Enter data for Frame 1: PacketOne
  Enter data for Frame 2: PacketTwo
  Enter data for Frame 3: PacketThree
  Enter data for Frame 4: PacketFour
  Enter frame number to simulate loss (-1 for no loss): 1

Expected Trace (highlights Selective Repeat vs Go-Back-N):
  1. Sender sends C|5|3, then sends Frame 0, intentionally drops Frame 1,
     and sends Frame 2.
  2. Receiver gets Frame 0 -> ACK 0 sent -> Delivered Frame 0 : PacketZero (base=1).
  3. Receiver gets Frame 2 (out of order, inside window [1, 4)) ->
     "Frame 2 accepted and buffered." + "ACK 2 sent." (NOT discarded!)
  4. Notice Sender's window does NOT slide past base=1 yet because Frame 1 is
     still unacked, even though ACK 2 was received!
  5. After 1000 ms, Frame 1's individual timer expires:
     "Timeout for Frame 1" -> "Retransmitting Frame 1" (ONLY Frame 1 is resent,
     NOT Frame 2!).
  6. Receiver gets Frame 1 -> "Frame 1 accepted and buffered." -> "ACK 1 sent."
     -> Immediately delivers BOTH Frame 1 ("PacketOne") AND buffered Frame 2
     ("PacketTwo") in order, sliding receiver base to 3!
  7. Sender gets ACK 1 -> slides base past 1 and 2 to 3 -> sends Frames 3 & 4
     -> receives ACK 3 & ACK 4 -> sends END -> "All frames transmitted successfully!"

--- Test Case 2: Lossless Transmission (lossFrame = -1) ---
  Sender Input: totalFrames = 3, windowSize = 2, lossFrame = -1
  -> Frames 0, 1, 2 delivered immediately in order with 0 timeouts.

--- Test Case 3: Invalid Inputs ---
  totalFrames = 0 or lossFrame = 9 -> Prints "Invalid input!" / "Invalid frame number!"
  and exits cleanly.


================================================================================
ALGORITHM
================================================================================
A. Sender Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket using socket() and set receiver address to
   127.0.0.1:5000.
3. Read totalFrames, windowSize, data for each frame, and lossFrame (-1 for
   no simulated loss).
4. Send the configuration packet "C|<totalFrames>|<windowSize>" using sendto().
5. Initialize:
   - acked[0..totalFrames-1] = false
   - dropped[0..totalFrames-1] = false
   - timer[0..totalFrames-1]
   - base = 0, nextSeq = 0
6. While base < totalFrames:
   a. For all nextSeq < totalFrames and nextSeq < base + windowSize:
      - Send frame "D|<nextSeq>|<data>" (or simulate dropping it once if
        nextSeq == lossFrame) and record its start timestamp in timer[nextSeq].
      - Increment nextSeq.
   b. Poll for an incoming ACK using select() (200 ms wait).
   c. If an ACK "A|<seq>" arrives and base <= seq < nextSeq:
      - Mark acked[seq] = true.
   d. For every frame i from base to nextSeq - 1:
      - If !acked[i] and (now - timer[i]) >= TIMEOUT (1000 ms), retransmit ONLY
        frame i and reset timer[i].
   e. While base < totalFrames and acked[base] is true:
      - Increment base (slide the sending window forward).
7. Send the "END" message to the receiver using sendto().
8. Close the socket and terminate Winsock using WSACleanup().

B. Receiver Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket using socket() and bind it to port 5000 using bind().
3. Initialize base = 0 and initialized = false.
4. Wait for incoming packets using recvfrom().
5. If the packet is "END", terminate the receiving loop.
6. If the packet starts with "C|", parse totalFrames and windowSize, allocate
   received[] (all false) and buffer[], and set initialized = true.
7. If initialized and the packet is a data frame "D|<seq>|<data>":
   a. If seq is inside the receiving window [base, base + windowSize):
      - If not already received, set received[seq] = true and store data in
        buffer[seq].
      - Otherwise, report a duplicate frame.
   b. If seq < base + windowSize, send an individual acknowledgement
      "A|<seq>" back to the sender using sendto().
   c. While base < totalFrames and received[base] is true:
      - Deliver buffer[base] in sequence order and increment base.
8. Repeat steps 4-7 until "END" is received.
9. Close the socket and terminate Winsock using WSACleanup().
*/
