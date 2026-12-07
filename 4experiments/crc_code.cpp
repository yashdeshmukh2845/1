// ============================================================================
// Experiment 4: Peer-to-Peer Error Detection using CRC-8 over UDP Sockets
//               (with Optional Error Injection & Wireshark Trace Capture)
// ============================================================================
// How it works:
//   1. Sender computes an 8-bit CRC remainder (using polynomial x^8 + x^2 + x + 1,
//      hex 0x07) over the message, converts it to an 8-char binary string, and
//      appends it to the message: payload = message + 8-bit-CRC.
//   2. Sender optionally flips 1 bit in the message to simulate channel noise.
//   3. Receiver splits payload into message + received 8-bit CRC, recomputes
//      CRC on the received message, and compares: match -> intact, mismatch ->
//      error detected -> request retransmission.

#include <iostream>   // For console I/O (cin, cout)
#include <string>     // For string manipulation (substr, getline, stoi)
#include <winsock2.h> // Windows Sockets API (UDP socket, bind, sendto, recvfrom)
#include <iomanip>    // Included for formatting support

using namespace std;

// CRC-8 polynomial: x^8 + x^2 + x + 1
// Binary polynomial: 100000111 (dropping the implicit MSB x^8 gives 00000111 = 0x07)

// ----------------------------------------------------------------------------
// Computes 8-bit CRC checksum over `data` (MSB-first modulo-2 division).
// ----------------------------------------------------------------------------
unsigned char calculateCRC(string data)
{
    unsigned char crc = 0x00; // Initial 8-bit shift register value

    for (unsigned char c : data)
    {
        crc ^= c; // Bring next byte of message into the CRC register

        // Divide by the 9-bit generator polynomial (0x107 -> top bit shifted out, XOR 0x07)
        for (int i = 0; i < 8; i++)
        {
            if (crc & 0x80) // If MSB (bit 7) is 1, polynomial divides here
                crc = (crc << 1) ^ 0x07;
            else
                crc <<= 1; // Otherwise just shift left by 1 bit
        }
    }

    return crc; // 8-bit remainder
}

// Convert CRC value into 8-bit binary string (e.g., 0x07 -> "00000111")
string toBinary(unsigned char crc)
{
    string result = "";

    for (int i = 7; i >= 0; i--)
    {
        result += ((crc >> i) & 1) ? '1' : '0';
    }

    return result;
}

// Convert binary string into CRC value (e.g., "00000111" -> 7)
unsigned char fromBinary(string bits)
{
    unsigned char value = 0;

    for (char b : bits)
    {
        value = (value << 1) | (b - '0');
    }

    return value;
}

// ---------------- SENDER ----------------

// ----------------------------------------------------------------------------
// Sender Role: Reads user messages, appends 8-bit CRC string, optionally flips
//              a chosen bit of a chosen character, and sends over UDP.
// ----------------------------------------------------------------------------
void sender(string ip, int port)
{
    // Create IPv4 UDP socket
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET)
    {
        cout << "Socket creation failed!\n";
        return;
    }

    // Set destination address structure (Receiver IP + Port)
    sockaddr_in peer{};
    peer.sin_family = AF_INET;                    // IPv4
    peer.sin_port = htons(port);                  // Port in network byte order
    peer.sin_addr.s_addr = inet_addr(ip.c_str()); // Convert dotted IP string to binary

    if (peer.sin_addr.s_addr == INADDR_NONE)
    {
        cout << "Invalid IP address!\n";
        closesocket(sock);
        return;
    }

    cout << "Sender ready -> " << ip << ":" << port << "\n";

    string msg, ans;

    while (true)
    {
        cout << "\nEnter message (exit to quit): ";

        if (!getline(cin, msg) || msg == "exit")
            break;

        if (msg.empty())
            continue;

        // Calculate CRC
        unsigned char crc = calculateCRC(msg);

        string crcBits = toBinary(crc);

        // Append CRC bits to message
        string payload = msg + crcBits;

        cout << "\n--- CRC ENCODING ---\n";

        cout << "Original message : " << msg << "\n";
        cout << "CRC value        : " << crcBits << "\n";
        cout << "Transmitted frame: " << payload << "\n";

        // Error injection (optional): flip 1 bit inside one character of the message
        cout << "\nInject an error? (y/n): ";
        getline(cin, ans);

        if (ans == "y" || ans == "Y")
        {
            string s;

            cout << "Character number (1-" << msg.size() << "): ";
            getline(cin, s);

            int ci = stoi(s);

            cout << "Bit position (1-8): ";
            getline(cin, s);

            int bp = stoi(s);

            if (ci >= 1 && ci <= (int)msg.size() &&
                bp >= 1 && bp <= 8)
            {
                // XOR byte with bitmask (1 << (bp - 1)) to flip that single bit
                payload[ci - 1] ^= (1 << (bp - 1));

                cout << "Error injected successfully!\n";
            }
            else
            {
                cout << "Invalid position. Sending without error.\n";
            }
        }

        // Send frame (message + 8-char CRC) over UDP to receiver
        int sent = sendto(
            sock,
            payload.c_str(),
            (int)payload.size(),
            0,
            (sockaddr*)&peer,
            sizeof(peer)
        );

        if (sent == SOCKET_ERROR)
        {
            cout << "Transmission failed!\n";
        }
        else
        {
            cout << "\nSent " << sent << " bytes successfully.\n";
        }
    }

    closesocket(sock);
}

// ---------------- RECEIVER ----------------

// ----------------------------------------------------------------------------
// Receiver Role: Listens on UDP port, extracts message & appended CRC,
//                recomputes CRC on the received message, and checks equality.
// ----------------------------------------------------------------------------
void receiver(int port)
{
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET)
    {
        cout << "Socket creation failed!\n";
        return;
    }

    // Bind socket to listen on all local interfaces (0.0.0.0) at `port`
    sockaddr_in me{};
    me.sin_family = AF_INET;
    me.sin_addr.s_addr = htonl(INADDR_ANY);
    me.sin_port = htons(port);

    if (bind(sock, (sockaddr*)&me, sizeof(me)) == SOCKET_ERROR)
    {
        cout << "Bind failed (port already in use?)\n";
        closesocket(sock);
        return;
    }

    cout << "Receiver listening on UDP port "
         << port << "\n";

    char buffer[65536];

    while (true)
    {
        sockaddr_in from{};
        int fl = sizeof(from);

        // Wait for next UDP datagram from any sender
        int len = recvfrom(
            sock,
            buffer,
            sizeof(buffer),
            0,
            (sockaddr*)&from,
            &fl
        );

        if (len == SOCKET_ERROR)
        {
            cout << "Receive failed!\n";
            break;
        }

        string payload(buffer, len);

        cout << "\n=== PACKET RECEIVED ===\n";

        cout << "Source IP   : "
             << inet_ntoa(from.sin_addr) << "\n";

        cout << "Source Port : "
             << ntohs(from.sin_port) << "\n";

        cout << "Received frame: " << payload << "\n";

        // Minimum valid frame: at least 1 message char + 8 CRC bits = 9 bytes
        if (len < 9)
        {
            cout << "Invalid frame!\n";
            continue;
        }

        // Separate original message and CRC (last 8 chars are the binary CRC)
        string msg = payload.substr(0, len - 8);

        string receivedBits = payload.substr(len - 8, 8);

        unsigned char receivedCRC = fromBinary(receivedBits);

        // Calculate CRC again on the received message portion
        unsigned char calculatedCRC = calculateCRC(msg);

        cout << "\n--- CRC DECODING ---\n";

        cout << "Received CRC   : "
             << receivedBits << "\n";

        cout << "Calculated CRC : "
             << toBinary(calculatedCRC) << "\n";

        // Compare CRC values: if equal, no transmission error occurred
        if (receivedCRC == calculatedCRC)
        {
            cout << "\nNo error detected!\n";

            cout << "Recovered message: "
                 << msg << "\n";
        }
        else
        {
            // CRC detects errors but cannot correct them -> ARQ must retransmit
            cout << "\nERROR DETECTED!\n";

            cout << "Data is corrupted.\n";

            cout << "Request retransmission of the message.\n";
        }
    }

    closesocket(sock);
}

// ---------------- MAIN ----------------

// ----------------------------------------------------------------------------
// Main Entry Point: Initializes Winsock and runs either Receiver or Sender
//                   depending on command-line arguments.
// ----------------------------------------------------------------------------
int main(int argc, char* argv[])
{
    cout << unitbuf; // Flush stdout immediately after every output operation

    WSADATA wsa;

    // Initialize Windows Sockets v2.2
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        cout << "Winsock initialization failed!\n";
        return 1;
    }

    if (argc >= 3 && string(argv[1]) == "recv")
    {
        receiver(stoi(argv[2]));
    }
    else if (argc >= 4 && string(argv[1]) == "send")
    {
        sender(argv[2], stoi(argv[3]));
    }
    else
    {
        cout << "\nUsage:\n";

        cout << argv[0] << " recv <port>\n";

        cout << argv[0] << " send <ip> <port>\n";
    }

    WSACleanup(); // Clean up Winsock resources before exit

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 4:
Write a program for error detection and correction using CRC. Demonstrate the
packets captured traces using Wireshark Packet Analyzer Tool for peer to peer
mode.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile (Windows / MinGW g++):
  g++ crc_code.cpp -o crc_code.exe -lws2_32

Run (Open TWO terminals):
  Terminal 1 (Receiver - start first):
    .\crc_code.exe recv 5000

  Terminal 2 (Sender):
    .\crc_code.exe send 127.0.0.1 5000
    (Replace 127.0.0.1 with the receiver machine's LAN IP for two-PC peer mode.)

Wireshark Display Filter:
  udp.port == 5000


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Clean Transmission (No Error Injected) ---
Sender Input:
  Enter message (exit to quit): HELLO
  Inject an error? (y/n): n
Expected Sender Output:
  Original message : HELLO
  CRC value        : <8-bit binary CRC>
  Transmitted frame: HELLO<8-bit binary CRC>
  Sent 13 bytes successfully.
Expected Receiver Output:
  Received frame: HELLO<8-bit binary CRC>
  Received CRC   : <8-bit binary CRC>
  Calculated CRC : <matching 8-bit binary CRC>
  No error detected!
  Recovered message: HELLO

--- Test Case 2: Single-Bit Error Injected ---
Sender Input:
  Enter message (exit to quit): HELLO
  Inject an error? (y/n): y
  Character number (1-5): 2
  Bit position (1-8): 1
Expected Receiver Output:
  Received frame: HDLLO<8-bit binary CRC>  ('E' ASCII 69 flipped bit 1 -> 'D' 68)
  Received CRC   : <original CRC>
  Calculated CRC : <different CRC>
  ERROR DETECTED!
  Data is corrupted.
  Request retransmission of the message.

--- Test Case 3: Invalid Error Position & Exit ---
Sender Input:
  Enter message (exit to quit): TEST
  Inject an error? (y/n): y
  Character number (1-4): 1
  Bit position (1-8): 12
  -> Prints "Invalid position. Sending without error." and sends clean frame.
  Enter message (exit to quit): exit
  -> Sender terminates cleanly.


================================================================================
ALGORITHM
================================================================================
A. Sender Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket using socket().
3. Configure the receiver's IP address and port number in sockaddr_in.
4. Read a message string msg from the user (stop if "exit").
5. Compute the 8-bit CRC of msg using generator polynomial 0x07 (x^8 + x^2 + x + 1):
   a. Initialize crc = 0x00.
   b. For each byte c in msg, XOR crc with c and shift left 8 times, XORing
      with 0x07 whenever the MSB (0x80) is 1.
6. Convert the 8-bit CRC to an 8-character binary string and append it to msg
   to form payload.
7. Ask the user whether to inject an error:
   - If yes, read character position and bit position (1-8) and flip that bit
     in payload.
8. Send payload to the receiver using sendto().
9. Repeat steps 4-8 until "exit" is entered, then close the socket and call
   WSACleanup().

B. Receiver Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket using socket() and bind it to INADDR_ANY and the
   listening port using bind().
3. Wait for an incoming frame using recvfrom().
4. Verify the received frame length is at least 9 bytes (1 char + 8 CRC bits).
5. Split the received payload into:
   - msg = first (len - 8) characters.
   - receivedBits = last 8 characters, converted to receivedCRC.
6. Recompute calculatedCRC on msg using the same CRC-8 polynomial 0x07.
7. Compare receivedCRC with calculatedCRC:
   - If equal, display "No error detected!" and print the recovered message.
   - If different, display "ERROR DETECTED!" and request retransmission.
8. Repeat steps 3-7 continuously until terminated, then close the socket and
   call WSACleanup().
*/
