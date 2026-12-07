// ============================================================================
// Experiment 11 (Server): TCP Berkeley Sockets — Arithmetic & Trigonometry
//                         Calculator Server
// ============================================================================
// Wire protocol between Client and Server:
//   Client sends a formatted ASCII string: "<op> <num1> <num2>"
//     - Arithmetic operators : '+' (add), '-' (sub), '*' (mul), '/' (div)
//     - Trig operators       : 's' (sin), 'c' (cos), 't' (tan) — angle in degrees
//   Server parses with sscanf(), computes result (with divide-by-zero & tan(90)
//   safety guards), and sends back "Result = <value>" or an error string.

#include <iostream>   // For console I/O (cout, endl)
#include <winsock2.h> // Windows Sockets API (socket, bind, listen, accept, recv, send)
#include <cmath>      // For sin(), cos(), tan(), fabs()
#include <cstring>    // For memset(), strlen()
#include <cstdio>     // For sscanf(), snprintf()

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

#define PORT 8080 // TCP port on which the Calculator Server listens

int main()
{
    WSADATA wsa;
    SOCKET serverSocket, clientSocket;
    sockaddr_in server, client;
    int clientSize = sizeof(client);

    // Initialize Winsock v2.2
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        cout << "Winsock initialization failed!" << endl;
        return 1;
    }

    // Create IPv4 TCP socket (SOCK_STREAM)
    serverSocket = socket(AF_INET, SOCK_STREAM, 0);

    if (serverSocket == INVALID_SOCKET)
    {
        cout << "Socket creation failed!" << endl;
        WSACleanup();
        return 1;
    }

    // Configure server address: listen on all local interfaces at port 8080
    server.sin_family = AF_INET;
    server.sin_addr.s_addr = INADDR_ANY;
    server.sin_port = htons(PORT);

    // Bind socket to address and port
    if (bind(serverSocket, (sockaddr*)&server,
             sizeof(server)) == SOCKET_ERROR)
    {
        cout << "Bind failed!" << endl;
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    // Listen for incoming client connections (queue up to 5 pending connections)
    listen(serverSocket, 5);

    cout << "Server waiting for client..." << endl;

    // Accept one incoming client connection (blocks until client connects)
    clientSocket = accept(serverSocket,
                          (sockaddr*)&client, &clientSize);

    if (clientSocket == INVALID_SOCKET)
    {
        cout << "Accept failed!" << endl;
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    cout << "Client connected!" << endl;

    char buffer[100];

    // Continuously service calculation requests until the client disconnects
    while (true)
    {
        memset(buffer, 0, sizeof(buffer));

        int bytes = recv(clientSocket, buffer,
                         sizeof(buffer) - 1, 0);

        if (bytes <= 0) // <= 0 means client closed connection or socket error
            break;

        buffer[bytes] = '\0'; // Ensure null-termination before sscanf

        char operation;
        double a, b = 0, result = 0;

        // Read operation character and two operands: "<op> <a> <b>"
        if (sscanf(buffer, " %c %lf %lf",
                   &operation, &a, &b) != 3)
        {
            const char* msg = "Invalid input";
            send(clientSocket, msg,
                 (int)strlen(msg), 0);
            continue;
        }

        switch (operation)
        {
            // Arithmetic operations
            case '+':
                result = a + b;
                break;

            case '-':
                result = a - b;
                break;

            case '*':
                result = a * b;
                break;

            case '/':
                if (b == 0) // Guard against division by zero
                {
                    snprintf(buffer, sizeof(buffer),
                             "Error: Division by zero");
                    send(clientSocket, buffer,
                         (int)strlen(buffer), 0);
                    continue;
                }
                result = a / b;
                break;

            // Trigonometric operations
            // Angles are in degrees; C++ <cmath> expects radians -> multiply by pi/180

            case 's':
                result = sin(a * 3.141592653589793 / 180);
                break;

            case 'c':
                result = cos(a * 3.141592653589793 / 180);
                break;

            case 't':
                // Tangent is undefined when cos(angle) == 0 (e.g., 90 deg, 270 deg)
                if (fabs(cos(a * 3.141592653589793 / 180))
                    < 1e-12)
                {
                    snprintf(buffer, sizeof(buffer),
                             "Error: Tangent undefined");
                    send(clientSocket, buffer,
                         (int)strlen(buffer), 0);
                    continue;
                }
                result = tan(a * 3.141592653589793 / 180);
                break;

            default:
                snprintf(buffer, sizeof(buffer),
                         "Invalid operation");
                send(clientSocket, buffer,
                     (int)strlen(buffer), 0);
                continue;
        }

        // Prepare formatted result string
        snprintf(buffer, sizeof(buffer),
                 "Result = %.6f", result);

        // Send result back to client over TCP
        send(clientSocket, buffer,
             (int)strlen(buffer), 0);

        cout << "Request: " << operation
             << " | " << a << " " << b << endl;

        cout << buffer << endl;
    }

    cout << "Client disconnected!" << endl;

    // Close both sockets and clean up Winsock
    closesocket(clientSocket);
    closesocket(serverSocket);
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
--- Test Case 1: Arithmetic Operations (+, -, *, /) ---
- Addition:       "+" 15 25    -> Server prints & sends: Result = 40.000000
- Subtraction:    "-" 15 25    -> Server prints & sends: Result = -10.000000
- Multiplication: "*" 6 7      -> Server prints & sends: Result = 42.000000
- Division:       "/" 22 4     -> Server prints & sends: Result = 5.500000
- Divide by Zero: "/" 10 0     -> Server sends: Error: Division by zero

--- Test Case 2: Trigonometric Operations (s, c, t in degrees) ---
- Sine:           "s" 30       -> Server prints & sends: Result = 0.500000
- Cosine:         "c" 60       -> Server prints & sends: Result = 0.500000
- Tangent:        "t" 45       -> Server prints & sends: Result = 1.000000
- Undefined Tan:  "t" 90       -> Server sends: Error: Tangent undefined

--- Test Case 3: Invalid Operator & Disconnect ---
- Operator 'x' -> Server sends: Invalid operation
- Client enters 0 (Exit) -> Server prints "Client disconnected!" and exits.


================================================================================
ALGORITHM
================================================================================
A. Server Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Create a TCP socket (AF_INET, SOCK_STREAM) using socket().
3. Configure server address with AF_INET, INADDR_ANY, and port 8080.
4. Bind the socket using bind() and listen for connections using listen().
5. Accept an incoming client connection using accept().
6. Loop continuously:
   a. Clear buffer and receive a calculation request using recv(); break if
      bytes <= 0 (client disconnected).
   b. Parse operation, operand a, and operand b from buffer using sscanf().
   c. If parsing fails, send "Invalid input" and continue.
   d. Perform the requested operation using switch(operation):
      - '+', '-', '*': compute a + b, a - b, or a * b.
      - '/': if b == 0, send "Error: Division by zero"; else compute a / b.
      - 's', 'c': convert angle a from degrees to radians and compute sin/cos.
      - 't': if |cos(rad)| < 1e-12, send "Error: Tangent undefined"; else
        compute tan(rad).
      - default: send "Invalid operation".
   e. Format "Result = <value>" using snprintf() and send it back to the
      client using send().
7. Close clientSocket and serverSocket, and terminate Winsock using WSACleanup().
*/
