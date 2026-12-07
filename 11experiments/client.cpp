// ============================================================================
// Experiment 11 (Client): TCP Berkeley Sockets — Arithmetic & Trigonometry
//                         Calculator Client
// ============================================================================
// Connects to the Calculator Server at 127.0.0.1:8080 via TCP, presents a menu
// for Arithmetic (+, -, *, /) or Trigonometry (sin, cos, tan in degrees),
// formats requests as "<op> <a> <b>", and displays the server's response.

#include <iostream>   // For console I/O (cin, cout)
#include <winsock2.h> // Windows Sockets API (socket, connect, send, recv)
#include <string>     // For std::string

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080 // Server TCP port

int main()
{
    WSADATA wsa;
    SOCKET clientSocket;
    sockaddr_in server;

    // Initialize Winsock v2.2
    WSAStartup(MAKEWORD(2, 2), &wsa);

    // Create IPv4 TCP socket (SOCK_STREAM)
    clientSocket = socket(AF_INET, SOCK_STREAM, 0);

    // Configure target server address (localhost 127.0.0.1, port 8080)
    server.sin_family = AF_INET;
    server.sin_port = htons(PORT);
    server.sin_addr.s_addr = inet_addr("127.0.0.1");

    // Connect to server (TCP 3-way handshake)
    if (connect(clientSocket,
        (sockaddr*)&server, sizeof(server)) < 0)
    {
        cout << "Connection failed!" << endl;
        closesocket(clientSocket);
        WSACleanup();
        return 1;
    }

    cout << "Connected to Calculator Server!" << endl;

    int choice;
    double a, b;
    char operation;
    char buffer[100];

    while (true)
    {
        cout << "\n===== TCP CALCULATOR =====\n";
        cout << "1. Arithmetic Calculator\n";
        cout << "2. Trigonometry Calculator\n";
        cout << "0. Exit\n";
        cout << "Enter choice: ";
        cin >> choice;

        if (choice == 0)
            break;

        if (choice == 1)
        {
            cout << "\n--- Arithmetic Operations ---\n";
            cout << "+ : Addition\n";
            cout << "- : Subtraction\n";
            cout << "* : Multiplication\n";
            cout << "/ : Division\n";

            cout << "Enter operator: ";
            cin >> operation;

            cout << "Enter two numbers: ";
            cin >> a >> b;

            // Format request as "<op> <a> <b>" to match server's sscanf()
            snprintf(buffer, sizeof(buffer),
                     "%c %.6f %.6f",
                     operation, a, b);
        }
        else if (choice == 2)
        {
            cout << "\n--- Trigonometric Operations ---\n";
            cout << "s : Sine\n";
            cout << "c : Cosine\n";
            cout << "t : Tangent\n";

            cout << "Enter operation: ";
            cin >> operation;

            cout << "Enter angle in degrees: ";
            cin >> a;

            // Send dummy second operand '0' so server's 3-item sscanf succeeds uniformly
            snprintf(buffer, sizeof(buffer),
                     "%c %.6f 0", operation, a);
        }
        else
        {
            cout << "Invalid choice!" << endl;
            continue;
        }

        // Send request to server
        send(clientSocket, buffer,
             (int)strlen(buffer), 0);

        // Receive result from server
        memset(buffer, 0, sizeof(buffer));

        int bytes = recv(clientSocket, buffer,
                         sizeof(buffer) - 1, 0);

        if (bytes <= 0)
        {
            cout << "Server disconnected!" << endl;
            break;
        }

        buffer[bytes] = '\0'; // Null-terminate reply string

        cout << "\nServer Response: "
             << buffer << endl;
    }

    // Close TCP socket (sends FIN to server) and release Winsock
    closesocket(clientSocket);
    WSACleanup();

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 11:
Write a program using TCP Berkeley socket primitives for wired /wireless
network for following. Demonstrate the packets captured traces using
Wireshark/Fiddler for traffic analysis tool in peer to peer mode.
  a. Calculator (Arithmetic)
  b. Calculator (Trigonometry)


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile Both Files (Windows / MinGW g++):
  g++ server.cpp -o server.exe -lws2_32
  g++ client.cpp -o client.exe -lws2_32

Run (Open TWO terminals):
  Terminal 1 (Server - start first):
    .\server.exe

  Terminal 2 (Client):
    .\client.exe

Wireshark Display Filter:
  tcp.port == 8080


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Arithmetic (Choice 1) ---
  Input: choice=1, operator='+', numbers=15 25
  Output: Server Response: Result = 40.000000

  Input: choice=1, operator='/', numbers=10 0
  Output: Server Response: Error: Division by zero

--- Test Case 2: Trigonometry (Choice 2) ---
  Input: choice=2, operation='s', angle=30
  Output: Server Response: Result = 0.500000

  Input: choice=2, operation='t', angle=90
  Output: Server Response: Error: Tangent undefined

--- Test Case 3: Invalid Menu Choice & Exit ---
  Input: choice=9 -> Prints "Invalid choice!" and re-displays menu.
  Input: choice=0 -> Closes socket and exits cleanly.


================================================================================
ALGORITHM
================================================================================
B. Client Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a TCP socket (AF_INET, SOCK_STREAM) using socket().
3. Configure server address to 127.0.0.1 and port 8080.
4. Connect to the calculator server using connect().
5. Loop continuously:
   a. Display the calculator menu (1. Arithmetic, 2. Trigonometry, 0. Exit)
      and read choice.
   b. If choice == 0, break out of the loop.
   c. If choice == 1:
      - Read arithmetic operator (+, -, *, /) and two operands a, b.
      - Format request string "<operator> <a> <b>" using snprintf().
   d. Else if choice == 2:
      - Read trigonometric operation (s, c, t) and angle a in degrees.
      - Format request string "<operation> <a> 0" using snprintf().
   e. Else print "Invalid choice!" and continue.
   f. Send the formatted request to the server using send().
   g. Receive the computed response from the server using recv() and display it.
6. Close clientSocket using closesocket() and terminate Winsock using
   WSACleanup().
*/
