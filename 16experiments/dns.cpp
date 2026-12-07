// ============================================================================
// Experiment 16: DNS Lookup Program (Forward DNS: URL -> IP & Reverse DNS: IP -> URL)
// ============================================================================
// DNS (Domain Name System) translates human-readable hostnames (e.g.,
// www.google.com) into IPv4/IPv6 addresses and vice versa (reverse PTR lookup).
// Windows Sockets API provides modern, IPv4+IPv6-compatible functions:
//   - getaddrinfo() : Resolves a hostname (or parses numeric IP) into sockaddr list
//   - getnameinfo() : Converts sockaddr back to numeric IP string (NI_NUMERICHOST)
//                     or resolves it via reverse DNS to a hostname (NI_NAMEREQD)

// Define _WIN32_WINNT >= 0x0501 (Windows XP+) so MinGW exposes getaddrinfo/getnameinfo
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif

#include <iostream>   // For console I/O (cin, cout)
#include <winsock2.h> // Core Windows Sockets API (WSAStartup, WSACleanup)
#include <ws2tcpip.h> // Modern DNS resolution API (addrinfo, getaddrinfo, getnameinfo)
#include <string>     // For std::string

#pragma comment(lib, "ws2_32.lib") // MSVC linker hint; MinGW g++ needs -lws2_32

using namespace std;

int main()
{
    WSADATA wsa;
    
    // Initialize Winsock v2.2 (required even for DNS calls on Windows)
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        cout << "Winsock initialization failed!";
        return 1;
    }

    int choice;
    
    cout << "\n===== DNS LOOKUP PROGRAM =====\n";
    cout << "1. URL to IP Address\n";
    cout << "2. IP Address to URL\n";
    cout << "Enter your choice: ";
    cin >> choice;

    // ------------------------------------------------------------------------
    // OPTION 1: Forward DNS Lookup (Hostname / URL -> IPv4 & IPv6 Addresses)
    // ------------------------------------------------------------------------
    if (choice == 1)
    {
        string hostname;

        cout << "Enter URL (e.g. www.google.com): ";
        cin >> hostname;

        struct addrinfo hints = {};     // Criteria restricting returned address types
        struct addrinfo *result = NULL; // Linked list of resolved addresses allocated by OS

        hints.ai_family = AF_UNSPEC;     // Accept BOTH IPv4 (AF_INET) and IPv6 (AF_INET6)
        hints.ai_socktype = SOCK_STREAM; // Avoid duplicate entries across TCP/UDP/RAW

        // Perform forward DNS query
        int status = getaddrinfo(
            hostname.c_str(),
            NULL,
            &hints,
            &result
        );

        if (status != 0)
        {
            cout << "DNS Lookup Failed!\n";
        }
        else
        {
            cout << "\nIP Address(es):\n";

            char ip[NI_MAXHOST]; // Buffer large enough for any IPv4 or IPv6 text address

            // Walk the linked list of all resolved addresses for this domain
            for (struct addrinfo *p = result; p != NULL; p = p->ai_next)
            {
                if (p->ai_family != AF_INET &&
                    p->ai_family != AF_INET6)
                {
                    continue;
                }

                // NI_NUMERICHOST tells getnameinfo() to format raw binary IP as readable text
                status = getnameinfo(
                    p->ai_addr,
                    (socklen_t)p->ai_addrlen,
                    ip,
                    sizeof(ip),
                    NULL,
                    0,
                    NI_NUMERICHOST
                );

                if (status == 0)
                    cout << ip << endl;
                else
                    cout << "Unable to format IP address (error "
                         << status << ").\n";
            }

            // Free the linked list allocated by getaddrinfo() to prevent memory leak
            freeaddrinfo(result);
        }
    }
    // ------------------------------------------------------------------------
    // OPTION 2: Reverse DNS Lookup (IP Address -> Hostname / Domain Name)
    // ------------------------------------------------------------------------
    else if (choice == 2)
    {
        string ipAddress;

        cout << "Enter IP Address (e.g. 8.8.8.8): ";
        cin >> ipAddress;

        char hostname[NI_MAXHOST];
        struct addrinfo hints = {};
        struct addrinfo *result = NULL;
        hints.ai_family = AF_UNSPEC;     // Support both IPv4 and IPv6 addresses
        hints.ai_socktype = SOCK_STREAM;
        hints.ai_flags = AI_NUMERICHOST; // Treat input strictly as a numeric IP (no DNS yet)

        // Convert numeric IP string into an OS-independent sockaddr structure
        int status = getaddrinfo(
            ipAddress.c_str(),
            NULL,
            &hints,
            &result
        );

        if (status != 0)
        {
            cout << "Invalid IP Address!\n";
            WSACleanup();
            return 0;
        }

        // NI_NAMEREQD requires a reverse DNS PTR record; fails if none exists
        status = getnameinfo(
            result->ai_addr,
            (socklen_t)result->ai_addrlen,
            hostname,
            sizeof(hostname),
            NULL,
            0,
            NI_NAMEREQD
        );
        freeaddrinfo(result);

        if (status != 0)
        {
            cout << "Reverse DNS Lookup Failed!\n";
        }
        else
        {
            cout << "\nHostname: " << hostname << endl;
        }
    }
    else
    {
        cout << "Invalid choice!";
    }

    // Cleanup Winsock resources
    WSACleanup();

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 16:
Write a program for DNS lookup. Given an IP address as input, it should return
URL and vice Versa.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile (Windows / MinGW g++):
  g++ dns.cpp -o dns.exe -lws2_32

Run:
  .\dns.exe
  (Requires active Internet/DNS connection for external domains like
   www.google.com or 8.8.8.8; 127.0.0.1 / localhost works offline.)

Wireshark Display Filter (to observe DNS packets on port 53):
  dns || udp.port == 53


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
--- Test Case 1: Forward DNS (URL to IP Address - Choice 1) ---
Input:
  Enter your choice: 1
  Enter URL (e.g. www.google.com): www.google.com
Expected Output (IPs vary by region/DNS):
  IP Address(es):
  142.250.193.196
  2404:6800:4009:82b::2004

--- Test Case 2: Reverse DNS (IP Address to URL - Choice 2) ---
Input:
  Enter your choice: 2
  Enter IP Address (e.g. 8.8.8.8): 8.8.8.8
Expected Output:
  Hostname: dns.google

--- Test Case 3: Localhost Offline Test ---
  Choice 1, "localhost" -> Prints 127.0.0.1 / ::1
  Choice 2, "127.0.0.1" -> Prints local machine hostname

--- Test Case 4: Error Cases ---
  - Choice 1 with nonexistent domain ("nonexistent.invalid.xyz") ->
    "DNS Lookup Failed!"
  - Choice 2 with malformed IP ("999.999.999.999") ->
    "Invalid IP Address!"
  - Choice 2 with valid IP lacking a PTR record ->
    "Reverse DNS Lookup Failed!"
  - Choice 5 -> "Invalid choice!"


================================================================================
ALGORITHM
================================================================================
A. Main & Forward DNS (URL to IP) Algorithm
1. Start the program and initialize Winsock using WSAStartup().
2. Display menu choices (1. URL to IP Address, 2. IP Address to URL) and read
   choice.
3. If choice == 1:
   a. Read hostname string from the user (without "http://" prefix).
   b. Set hints with ai_family = AF_UNSPEC and ai_socktype = SOCK_STREAM.
   c. Call getaddrinfo() to resolve hostname into a linked list result.
   d. If status != 0, report "DNS Lookup Failed!".
   e. Otherwise, traverse each node p in result:
      - Filter for AF_INET (IPv4) or AF_INET6 (IPv6).
      - Call getnameinfo() with NI_NUMERICHOST flag to convert binary IP to
        string and print it.
   f. Free the linked list using freeaddrinfo(result).

B. Reverse DNS (IP to URL) Algorithm
1. If choice == 2:
   a. Read numeric ipAddress string from the user.
   b. Set hints with ai_family = AF_UNSPEC, ai_socktype = SOCK_STREAM, and
      ai_flags = AI_NUMERICHOST.
   c. Call getaddrinfo() to parse ipAddress into a sockaddr structure; if it
      fails, print "Invalid IP Address!" and exit.
   d. Call getnameinfo() with NI_NAMEREQD flag to perform a reverse DNS lookup
      into hostname, then call freeaddrinfo(result).
   e. If status != 0, print "Reverse DNS Lookup Failed!"; otherwise display
      hostname.
2. Terminate Winsock using WSACleanup() and exit.
*/
