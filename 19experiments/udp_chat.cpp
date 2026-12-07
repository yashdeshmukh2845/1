// ============================================================================
// Experiment 19: Multithreaded Peer-to-Peer UDP Chat Application
// ============================================================================
// Architecture (Symmetric Peer-to-Peer):
//   Both peers run the exact same executable (`udp_chat.exe`)!
//   - Binds a local UDP socket to PORT (8080) to receive incoming datagrams.
//   - Uses a 1000 ms SO_RCVTIMEO timeout so `receiveMessages` periodically wakes
//     up to check the atomic `running` flag when the user types "exit".
//   - Spawns TWO worker threads via `_beginthreadex()`:
//       1. `receiveMessages` : Continuously listens with recvfrom() and prints
//                              "Peer: <msg>".
//       2. `sendMessages`    : Reads user input with getline() and transmits
//                              datagrams to `peerAddress` with sendto().
//   Note: On a single PC, both instances cannot bind to port 8080 on INADDR_ANY
//   at the same time; test across TWO PCs on LAN/Wi-Fi (using each other's IP).

#include <iostream>   // For console I/O (cin, cout, cerr, endl)
#include <winsock2.h> // Windows Sockets API (UDP socket, bind, sendto, recvfrom, setsockopt)
#include <process.h>  // For _beginthreadex()
#include <string>     // For std::string

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080        // Symmetric UDP port used by both peers
#define BUFFER_SIZE 1024 // Max chat message size

SOCKET sock;                  // Shared UDP socket used by both threads
sockaddr_in peerAddress{};    // Remote peer's IP + port 8080
volatile LONG running = 1;    // Thread-safe run flag (1 = active, 0 = shutting down)

// Thread for receiving messages from the remote peer
unsigned __stdcall receiveMessages(void*)
{
    char buffer[BUFFER_SIZE];

    // Atomic check of `running` flag using InterlockedCompareExchange
    while (InterlockedCompareExchange(&running, 1, 1) != 0)
    {
        sockaddr_in sender{};
        int senderSize = sizeof(sender);
        int bytes = recvfrom(
            sock,
            buffer,
            BUFFER_SIZE - 1,
            0,
            (sockaddr*)&sender,
            &senderSize
        );

        if (bytes == SOCKET_ERROR)
        {
            int error = WSAGetLastError();
            if (InterlockedCompareExchange(&running, 1, 1) == 0)
                break;
            // SO_RCVTIMEO expired (normal every 1 sec); re-check `running` and loop
            if (error == WSAETIMEDOUT)
                continue;

            cerr << "Receive failed: " << error << endl;
            break;
        }

        buffer[bytes] = '\0';

        // Print received message and restore "You: " prompt
        cout << "\n\nPeer: " << buffer << endl;
        cout << "You: ";
        cout.flush();
    }

    return 0;
}

// Thread for reading user input and sending UDP datagrams to the remote peer
unsigned __stdcall sendMessages(void*)
{
    string message;

    while (InterlockedCompareExchange(&running, 1, 1) != 0)
    {
        cout << "You: ";
        if (!getline(cin, message))
        {
            InterlockedExchange(&running, 0);
            break;
        }

        if (message == "exit")
        {
            // Signal receiver thread to stop cleanly
            InterlockedExchange(&running, 0);
            break;
        }

        if (sendto(
            sock,
            message.c_str(),
            (int)message.length(),
            0,
            (sockaddr*)&peerAddress,
            sizeof(peerAddress)
        ) == SOCKET_ERROR)
        {
            cerr << "Send failed: " << WSAGetLastError() << endl;
            InterlockedExchange(&running, 0);
            break;
        }
    }

    return 0;
}

int main()
{
    WSADATA wsa;

    // Initialize Winsock v2.2
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        cout << "Winsock initialization failed!";
        return 1;
    }

    // Create IPv4 UDP socket (SOCK_DGRAM)
    sock = socket(AF_INET, SOCK_DGRAM, 0);

    if (sock == INVALID_SOCKET)
    {
        cerr << "Socket creation failed: "
             << WSAGetLastError() << endl;
        WSACleanup();
        return 1;
    }

    // Set 1-second receive timeout so receiveMessages() never hangs permanently on exit
    DWORD receiveTimeout = 1000;
    if (setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO,
                   (const char*)&receiveTimeout,
                   sizeof(receiveTimeout)) == SOCKET_ERROR)
    {
        cerr << "Could not set receive timeout: "
             << WSAGetLastError() << endl;
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    // Bind local UDP socket to port 8080 on all interfaces
    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_port = htons(PORT);
    local.sin_addr.s_addr = INADDR_ANY;

    if (bind(sock, (sockaddr*)&local, sizeof(local)) == SOCKET_ERROR)
    {
        cerr << "Bind failed: " << WSAGetLastError() << endl;
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    // Enter remote peer's IPv4 address
    string peerIP;

    cout << "===== UDP MULTITHREADED CHAT =====\n";
    cout << "Enter Peer IP Address: ";
    cin >> peerIP;
    cin.ignore(); // Flush newline before sender thread calls getline()

    peerAddress.sin_family = AF_INET;
    peerAddress.sin_port = htons(PORT);

    peerAddress.sin_addr.s_addr = inet_addr(peerIP.c_str());
    if (peerAddress.sin_addr.s_addr == INADDR_NONE)
    {
        cout << "Invalid IP address!";
        closesocket(sock);
        WSACleanup();
        return 1;
    }

    cout << "\nChat started successfully!\n";
    cout << "Type 'exit' to quit.\n\n";

    // Start receiving thread
    uintptr_t receiverId = _beginthreadex(
        NULL, 0, receiveMessages, NULL, 0, NULL
    );
    if (receiverId == 0)
    {
        cerr << "Could not start receiver thread." << endl;
        closesocket(sock);
        WSACleanup();
        return 1;
    }
    HANDLE receiverThread = reinterpret_cast<HANDLE>(receiverId);

    // Start sending thread
    uintptr_t senderId = _beginthreadex(
        NULL, 0, sendMessages, NULL, 0, NULL
    );
    if (senderId == 0)
    {
        cerr << "Could not start sender thread." << endl;
        InterlockedExchange(&running, 0);
        WaitForSingleObject(receiverThread, INFINITE);
        CloseHandle(receiverThread);
        closesocket(sock);
        WSACleanup();
        return 1;
    }
    HANDLE senderThread = reinterpret_cast<HANDLE>(senderId);

    // Wait for sender thread to finish (when user types "exit")
    WaitForSingleObject(senderThread, INFINITE);
    CloseHandle(senderThread);

    // Stop receiver thread and wait up to 1s (SO_RCVTIMEO) for it to exit
    InterlockedExchange(&running, 0);
    WaitForSingleObject(receiverThread, INFINITE);
    CloseHandle(receiverThread);
    closesocket(sock);

    WSACleanup();

    cout << "\nChat ended.\n";

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 19:
Write a program using UDP Berkeley socket primitives for wired /wireless
network for Multithreaded chat. Demonstrate the packets captured traces using
Wireshark/Fiddler for traffic analysis tool in peer to peer mode.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile (Windows / MinGW g++):
  g++ udp_chat.cpp -o udp_chat.exe -lws2_32

Run:
  Peer-to-Peer across TWO PCs on Wired/Wi-Fi LAN (recommended, since both bind
  to UDP port 8080):
    PC 1 (e.g. 192.168.1.10): .\udp_chat.exe  -> Enter Peer IP: 192.168.1.20
    PC 2 (e.g. 192.168.1.20): .\udp_chat.exe  -> Enter Peer IP: 192.168.1.10

  Single-PC Loopback Self-Echo Test:
    .\udp_chat.exe -> Enter Peer IP: 127.0.0.1
    (Every message you type echoes back immediately as "Peer: <msg>"!)

Wireshark Display Filter:
  udp.port == 8080


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Two-PC Peer-to-Peer Bidirectional Chat ---
  PC 1 Input:
    Enter Peer IP Address: 192.168.1.20
    You: Hi from PC 1!
  PC 2 Output & Reply:
    Peer: Hi from PC 1!
    You: Hello PC 1, UDP packet received!
  PC 1 Output:
    Peer: Hello PC 1, UDP packet received!

--- Test Case 2: Single-PC Loopback Echo Test (127.0.0.1) ---
  Input:
    Enter Peer IP Address: 127.0.0.1
    You: Testing UDP multithreaded chat
  Expected Output:
    Peer: Testing UDP multithreaded chat
    You:

--- Test Case 3: Graceful Exit & Error Handling ---
  - Type "exit" -> Sets running = 0, joins both threads within <= 1 second,
    prints "Chat ended.", and exits cleanly.
  - Entering invalid IP (e.g., "xyz") -> Prints "Invalid IP address!" and exits.
  - Running a second instance on the same PC -> Prints "Bind failed: 10048"
    (WSAEADDRINUSE) since port 8080 is already bound.


================================================================================
ALGORITHM
================================================================================
A. Main Initialization Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a UDP socket (AF_INET, SOCK_DGRAM) using socket().
3. Set a 1000 ms receive timeout (SO_RCVTIMEO) on the socket using setsockopt().
4. Bind the socket to INADDR_ANY and port 8080 using bind().
5. Read the remote peer's IP address, validate it using inet_addr(), and
   store it with port 8080 in peerAddress.
6. Launch the receiver thread (receiveMessages) and sender thread
   (sendMessages) using _beginthreadex().
7. Wait for senderThread to finish, set running = 0 atomically, wait for
   receiverThread to finish, close the socket, and call WSACleanup().

B. Sender Thread Algorithm (sendMessages)
1. While running != 0:
   a. Prompt "You: " and read a line of text using getline().
   b. If input fails or equals "exit", set running = 0 and break.
   c. Transmit the message to peerAddress using sendto().

C. Receiver Thread Algorithm (receiveMessages)
1. While running != 0:
   a. Wait up to 1000 ms for an incoming datagram using recvfrom().
   b. If SOCKET_ERROR occurs due to WSAETIMEDOUT, continue the loop so the
      running flag is re-checked.
   c. Otherwise, null-terminate the received message, display "Peer: <msg>",
      and refresh the "You: " prompt.
*/
