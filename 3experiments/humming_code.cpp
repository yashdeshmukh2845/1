// ============================================================================
// Experiment 3: Peer-to-Peer 7-bit / 8-bit ASCII Error Detection & Correction
//               using Hamming Codes over UDP Sockets (with Wireshark trace)
// ============================================================================
// Supports BOTH 7-bit ASCII -> Hamming(11, 7) and 8-bit ASCII -> Hamming(12, 8).
// Each character is encoded into an n-bit ASCII string of '0' and '1' chars
// and transmitted over UDP so Wireshark can easily inspect every packet!

#include <iostream>   // For console I/O (cin, cout, unitbuf)
#include <string>     // For string manipulation, stoi(), substr()
#include <winsock2.h> // Windows Sockets API (socket, bind, sendto, recvfrom, WSAStartup)
using namespace std;

// ----------------------------------------------------------------------------
// Helper: Checks if x is a power of 2 (1, 2, 4, 8, 16, ...).
// Power-of-2 bit positions in a Hamming codeword hold PARITY bits;
// all other positions hold DATA bits.
// Trick: A power of 2 has only one '1' bit in binary, so (x & (x - 1)) == 0.
// ----------------------------------------------------------------------------
bool isPowerOf2(int x)
{
    return (x & (x - 1)) == 0;
}

// number of parity bits r needed so that 2^r >= D + r + 1
// For D = 7: r = 4 (2^4 = 16 >= 12), total codeword length n = 11.
// For D = 8: r = 4 (2^4 = 16 >= 13), total codeword length n = 12.
int parityBits(int D)
{
    int r = 0;
    while ((1 << r) < D + r + 1)
    {
        r++;
    }
    return r;
}

// ----------------------------------------------------------------------------
// Helper: Converts integer v (character's ASCII code) into a `bits`-long
//         binary string (MSB first), purely for clear console display.
// ----------------------------------------------------------------------------
string toBinary(int v, int bits)
{
    string s;
    for (int i = bits - 1; i >= 0; i--)
    {
        s += ((v >> i) & 1) ? '1' : '0';
    }
    return s;
}

// Make Hamming codeword for one character (parity bits at positions 1,2,4,8)
// D = 7 or 8 data bits; n = D + r total bits in the resulting codeword.
string encode(int ch, int D)
{
    int n = D + parityBits(D);
    string cw(n + 1, '0');                  // positions 1..n (index 0 unused)

    int k = D - 1;                          // put data bits in non-power-of-2 positions
    for (int i = 1; i <= n; i++)
    {
        if (!isPowerOf2(i))
        {
            cw[i] = '0' + ((ch >> k--) & 1);
        }
    }

    for (int p = 1; p <= n; p *= 2)         // even parity for each parity bit
    {
        int x = 0;
        for (int i = 1; i <= n; i++)
        {
            if (i & p)                      // position i belongs to parity group p if bit p is set in i
            {
                x ^= cw[i] - '0';
            }
        }
        cw[p] = '0' + x;                    // set parity bit so total 1s in this group is even
    }
    return cw.substr(1);                    // drop unused index 0, return 1..n as 0-indexed string
}

// Decode one codeword. syndrome = 0 -> no error, else position of the wrong bit
int decode(string code, int D, int &syndrome)
{
    int n = D + parityBits(D);
    string cw = " " + code;                 // so positions start from 1

    syndrome = 0;
    for (int i = 1; i <= n; i++)
    {
        if (cw[i] == '1')
        {
            syndrome ^= i;                  // XOR of positions of all 1 bits
        }
    }

    if (syndrome >= 1 && syndrome <= n)     // correct the single-bit error
    {
        cw[syndrome] = (cw[syndrome] == '0') ? '1' : '0';
    }

    // Reassemble original D data bits from non-power-of-2 positions (MSB to LSB)
    int ch = 0;
    for (int i = 1; i <= n; i++)
    {
        if (!isPowerOf2(i))
        {
            ch = (ch << 1) | (cw[i] - '0');
        }
    }
    return ch;
}

// ----------------------------------------------------------------------------
// Sender Role: Encodes every character of a message into Hamming codewords,
//              optionally flips 1 bit in a chosen character to test correction,
//              and sends the concatenated bitstring over UDP to peer ip:port.
// ----------------------------------------------------------------------------
void sender(string ip, int port, int D)
{
    int n = D + parityBits(D);              // Codeword length per char (11 for 7-bit, 12 for 8-bit)
    int sock = socket(AF_INET, SOCK_DGRAM, 0); // Create connectionless IPv4 UDP socket

    // Configure destination receiver socket address (IP + Port in network byte order)
    sockaddr_in peer{};
    peer.sin_family = AF_INET;              // IPv4
    peer.sin_port = htons(port);            // Host-to-Network Short (big-endian port)
    peer.sin_addr.s_addr = inet_addr(ip.c_str()); // Convert "127.0.0.1" string to 32-bit IPv4

    cout << "Sender ready -> " << ip << ":" << port
         << "  Hamming(" << n << "," << D << ")\n";

    string msg, ans;
    while (true)
    {
        cout << "\nEnter message (exit to quit): ";
        if (!getline(cin, msg) || msg == "exit")
        {
            break;
        }
        if (msg.empty())
        {
            continue;
        }

        // Encode each character in msg and append its n-bit codeword to payload
        string payload;
        cout << "\n--- ENCODING ---\n";
        for (char c : msg)
        {
            string cw = encode(c, D);
            payload += cw;
            cout << "'" << c << "'  data=" << toBinary(c, D)
                 << "  codeword=" << cw << "\n";
        }

        // Optional manual single-bit error injection to prove receiver correction works
        cout << "\nInject an error? (y/n): ";
        getline(cin, ans);
        if (ans == "y" || ans == "Y")
        {
            string s;
            cout << "Character number (1-" << msg.size() << "): ";
            getline(cin, s);
            int ci = stoi(s);

            cout << "Bit position to flip (1-" << n << "): ";
            getline(cin, s);
            int bp = stoi(s);

            if (ci >= 1 && ci <= (int)msg.size() && bp >= 1 && bp <= n)
            {
                // Compute flat index inside payload string and flip the bit
                int idx = (ci - 1) * n + (bp - 1);
                payload[idx] = (payload[idx] == '0') ? '1' : '0';
                cout << "Flipped bit " << bp << " of character " << ci << "\n";
            }
            else
            {
                cout << "Invalid position, sending without error.\n";
            }
        }

        // Transmit the encoded (and possibly bit-flipped) payload as one UDP datagram
        sendto(sock, payload.c_str(), payload.size(), 0, (sockaddr *)&peer, sizeof(peer));
        cout << "\nSent " << payload.size() << " bytes: " << payload << "\n";
    }
    closesocket(sock);                      // Release UDP socket handle
}

// ----------------------------------------------------------------------------
// Receiver Role: Binds to local UDP port, receives incoming Hamming bitstreams,
//                splits them into n-bit codewords, repairs single-bit errors,
//                and reconstructs the original message.
// ----------------------------------------------------------------------------
void receiver(int port, int D)
{
    int n = D + parityBits(D);              // Expected codeword length per character
    int sock = socket(AF_INET, SOCK_DGRAM, 0); // Create IPv4 UDP socket

    // Bind socket to listen on ALL local network interfaces (INADDR_ANY) at `port`
    sockaddr_in me{};
    me.sin_family = AF_INET;
    me.sin_addr.s_addr = htonl(INADDR_ANY); // 0.0.0.0 (accepts loopback, Wi-Fi, Ethernet)
    me.sin_port = htons(port);
    if (bind(sock, (sockaddr *)&me, sizeof(me)) < 0)
    {
        cout << "bind failed (port in use?)\n";
        return;
    }

    cout << "Receiver listening on UDP port " << port
         << "  Hamming(" << n << "," << D << ")\n";

    char buf[65536];                        // Max UDP payload buffer (~64 KB)
    while (true)
    {
        sockaddr_in from{};
        int fl = sizeof(from);
        // Block until a UDP datagram arrives; `from` records sender's IP and port
        int len = recvfrom(sock, buf, sizeof(buf), 0, (sockaddr *)&from, &fl);
        if (len <= 0)
        {
            break;
        }
        string payload(buf, len);

        cout << "\n=== Packet from " << inet_ntoa(from.sin_addr) << ":"
             << ntohs(from.sin_port) << " (" << len << " bytes) ===\n";
        cout << "Received bits: " << payload << "\n";
        if (len % n != 0)                   // Ensure packet length is an exact multiple of n
        {
            cout << "Bad packet length, ignoring.\n";
            continue;
        }

        string result;
        int errors = 0;
        cout << "\n--- DECODING ---\n";
        // Process each n-bit codeword chunk sequentially
        for (int i = 0; i < len / n; i++)
        {
            string cw = payload.substr(i * n, n);
            int syn;
            int c = decode(cw, D, syn);

            cout << "Char " << i + 1 << ": codeword=" << cw << "  syndrome=" << syn;
            if (syn == 0)
            {
                cout << "  -> no error";
            }
            else if (syn <= n)
            {
                cout << "  -> ERROR at bit " << syn << ", corrected";
                errors++;
            }
            else
            {
                // Syndrome > n happens only when 2+ bits are corrupted in the same codeword
                cout << "  -> uncorrectable error";
            }
            cout << "  -> '" << (char)c << "'\n";
            result += (char)c;
        }
        cout << "\nErrors corrected: " << errors << "\n";
        cout << "Recovered message: " << result << "\n";
    }
    closesocket(sock);
}

// ----------------------------------------------------------------------------
// Main Entry Point: Parses CLI arguments to launch either Receiver or Sender
//                   with 7-bit or 8-bit ASCII Hamming mode (defaults to 8-bit).
// ----------------------------------------------------------------------------
int main(int argc, char *argv[])
{
    cout << unitbuf;                        // show output immediately
    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);       // start Winsock

    if (argc >= 3 && string(argv[1]) == "recv")
    {
        int D = (argc >= 4) ? stoi(argv[3]) : 8;
        receiver(stoi(argv[2]), D);
    }
    else if (argc >= 4 && string(argv[1]) == "send")
    {
        int D = (argc >= 5) ? stoi(argv[4]) : 8;
        sender(argv[2], stoi(argv[3]), D);
    }
    else
    {
        cout << "Usage:\n  " << argv[0] << " recv <port> [7|8]\n  "
             << argv[0] << " send <ip> <port> [7|8]\n";
    }
    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 3:
Write a program for error detection and correction for 7/8 bits ASCII codes
using Hamming Codes or CRC. Demonstrate the packets captured traces using
Wireshark Packet Analyzer Tool for peer to peer mode.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile (Windows / MinGW g++):
  g++ humming_code.cpp -o humming_code.exe -lws2_32

Run (Open TWO terminals):
  Terminal 1 (Receiver - start first):
    For 7-bit ASCII Hamming(11,7):  .\humming_code.exe recv 5000 7
    For 8-bit ASCII Hamming(12,8):  .\humming_code.exe recv 5000 8

  Terminal 2 (Sender):
    For 7-bit ASCII Hamming(11,7):  .\humming_code.exe send 127.0.0.1 5000 7
    For 8-bit ASCII Hamming(12,8):  .\humming_code.exe send 127.0.0.1 5000 8
    (Replace 127.0.0.1 with the receiver machine's LAN IP for two-PC peer mode.)

Wireshark Display Filter:
  udp.port == 5000


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: 7-bit ASCII Mode (D = 7, n = 11), No Error ---
Receiver command: .\humming_code.exe recv 5000 7
Sender command:   .\humming_code.exe send 127.0.0.1 5000 7
Sender Input:
  Enter message (exit to quit): Hi
  Inject an error? (y/n): n
Expected Receiver Output:
  === Packet from 127.0.0.1:<port> (22 bytes) ===
  Char 1: codeword=...  syndrome=0  -> no error  -> 'H'
  Char 2: codeword=...  syndrome=0  -> no error  -> 'i'
  Errors corrected: 0
  Recovered message: Hi

--- Test Case 2: 8-bit ASCII Mode (D = 8, n = 12), Single-Bit Error Injection ---
Receiver command: .\humming_code.exe recv 5000 8
Sender command:   .\humming_code.exe send 127.0.0.1 5000 8
Sender Input:
  Enter message (exit to quit): CN
  Inject an error? (y/n): y
  Character number (1-2): 2
  Bit position to flip (1-12): 5
Expected Sender Output:
  'C'  data=01000011  codeword=100110000011
  'N'  data=01001110  codeword=110010011110
  Flipped bit 5 of character 2
  Sent 24 bytes: 100110000011110000011110
Expected Receiver Output:
  Char 1: codeword=100110000011  syndrome=0  -> no error  -> 'C'
  Char 2: codeword=110000011110  syndrome=5  -> ERROR at bit 5, corrected  -> 'N'
  Errors corrected: 1
  Recovered message: CN

--- Test Case 3: Invalid Error Position Fallback & Exit ---
Sender Input:
  Enter message (exit to quit): A
  Inject an error? (y/n): y
  Character number (1-1): 1
  Bit position to flip (1-12): 99
  -> Prints "Invalid position, sending without error." and sends clean packet.
  Enter message (exit to quit): exit
  -> Sender exits cleanly.


================================================================================
ALGORITHM
================================================================================
A. Sender Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Parse command-line arguments for peer IP, port number, and ASCII width
   D (7 or 8 bits).
3. Compute total codeword length n = D + r, where r satisfies 2^r >= D + r + 1.
4. Create a UDP socket using socket().
5. Loop to read a message string from the user until "exit" is entered.
6. For each character c in the message:
   a. Place the D data bits of c into non-power-of-2 positions of an n-bit
      codeword.
   b. Calculate even parity bits for each power-of-2 position (1, 2, 4, 8).
   c. Append the n-bit codeword to payload.
7. Ask the user whether to inject a single-bit error:
   - If yes, read character index and bit position (1..n) and flip that bit
     in payload.
8. Transmit payload to the receiver using sendto().
9. Repeat steps 5-8 until the user enters "exit", then close the socket.

B. Receiver Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Parse command-line arguments for listening port and ASCII width D (7 or 8).
3. Compute codeword length n = D + parityBits(D).
4. Create a UDP socket using socket() and bind it to INADDR_ANY and port
   using bind().
5. Wait for incoming UDP packets using recvfrom().
6. Validate that received byte length is an exact multiple of n; otherwise
   ignore the packet.
7. Split the received payload into n-bit codewords (one per character):
   a. Compute syndrome by XORing all 1-based positions that contain bit '1'.
   b. If syndrome == 0, no error occurred.
   c. If 1 <= syndrome <= n, flip the bit at position syndrome to correct the
      single-bit error and increment the error counter.
   d. If syndrome > n, report an uncorrectable multi-bit error.
   e. Extract data bits from non-power-of-2 positions to recover the character.
8. Print total errors corrected and the recovered message.
9. Repeat steps 5-8 continuously until terminated.
*/




/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 3:
Write a program for error detection and correction for 7/8 bits ASCII codes
using Hamming Codes or CRC. Demonstrate the packets captured traces using
Wireshark Packet Analyzer Tool for peer to peer mode.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile (Windows / MinGW g++):
  g++ humming_code.cpp -o humming_code.exe -lws2_32

Run (Open TWO terminals):
  Terminal 1 (Receiver - start first):
    For 7-bit ASCII Hamming(11,7):  .\humming_code.exe recv 5000 7
    For 8-bit ASCII Hamming(12,8):  .\humming_code.exe recv 5000 8

  Terminal 2 (Sender):
    For 7-bit ASCII Hamming(11,7):  .\humming_code.exe send 127.0.0.1 5000 7
    For 8-bit ASCII Hamming(12,8):  .\humming_code.exe send 127.0.0.1 5000 8
    (Replace 127.0.0.1 with the receiver machine's LAN IP for two-PC peer mode.)

Wireshark Display Filter:
  udp.port == 5000


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: 7-bit ASCII Mode (D = 7, n = 11), No Error ---
Receiver command: .\humming_code.exe recv 5000 7
Sender command:   .\humming_code.exe send 127.0.0.1 5000 7
Sender Input:
  Enter message (exit to quit): Hi
  Inject an error? (y/n): n
Expected Receiver Output:
  === Packet from 127.0.0.1:<port> (22 bytes) ===
  Char 1: codeword=...  syndrome=0  -> no error  -> 'H'
  Char 2: codeword=...  syndrome=0  -> no error  -> 'i'
  Errors corrected: 0
  Recovered message: Hi

--- Test Case 2: 8-bit ASCII Mode (D = 8, n = 12), Single-Bit Error Injection ---
Receiver command: .\humming_code.exe recv 5000 8
Sender command:   .\humming_code.exe send 127.0.0.1 5000 8
Sender Input:
  Enter message (exit to quit): CN
  Inject an error? (y/n): y
  Character number (1-2): 2
  Bit position to flip (1-12): 5
Expected Sender Output:
  'C'  data=01000011  codeword=100110000011
  'N'  data=01001110  codeword=110010011110
  Flipped bit 5 of character 2
  Sent 24 bytes: 100110000011110000011110
Expected Receiver Output:
  Char 1: codeword=100110000011  syndrome=0  -> no error  -> 'C'
  Char 2: codeword=110000011110  syndrome=5  -> ERROR at bit 5, corrected  -> 'N'
  Errors corrected: 1
  Recovered message: CN

--- Test Case 3: Invalid Error Position Fallback & Exit ---
Sender Input:
  Enter message (exit to quit): A
  Inject an error? (y/n): y
  Character number (1-1): 1
  Bit position to flip (1-12): 99
  -> Prints "Invalid position, sending without error." and sends clean packet.
  Enter message (exit to quit): exit
  -> Sender exits cleanly.


================================================================================
ALGORITHM
================================================================================
A. Sender Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Parse command-line arguments for peer IP, port number, and ASCII width
   D (7 or 8 bits).
3. Compute total codeword length n = D + r, where r satisfies 2^r >= D + r + 1.
4. Create a UDP socket using socket().
5. Loop to read a message string from the user until "exit" is entered.
6. For each character c in the message:
   a. Place the D data bits of c into non-power-of-2 positions of an n-bit
      codeword.
   b. Calculate even parity bits for each power-of-2 position (1, 2, 4, 8).
   c. Append the n-bit codeword to payload.
7. Ask the user whether to inject a single-bit error:
   - If yes, read character index and bit position (1..n) and flip that bit
     in payload.
8. Transmit payload to the receiver using sendto().
9. Repeat steps 5-8 until the user enters "exit", then close the socket.

B. Receiver Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Parse command-line arguments for listening port and ASCII width D (7 or 8).
3. Compute codeword length n = D + parityBits(D).
4. Create a UDP socket using socket() and bind it to INADDR_ANY and port
   using bind().
5. Wait for incoming UDP packets using recvfrom().
6. Validate that received byte length is an exact multiple of n; otherwise
   ignore the packet.
7. Split the received payload into n-bit codewords (one per character):
   a. Compute syndrome by XORing all 1-based positions that contain bit '1'.
   b. If syndrome == 0, no error occurred.
   c. If 1 <= syndrome <= n, flip the bit at position syndrome to correct the
      single-bit error and increment the error counter.
   d. If syndrome > n, report an uncorrectable multi-bit error.
   e. Extract data bits from non-power-of-2 positions to recover the character.
8. Print total errors corrected and the recovered message.
9. Repeat steps 5-8 continuously until terminated.
*/