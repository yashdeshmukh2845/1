#include <iostream>
#include <string>
#include <winsock2.h>
using namespace std;

bool isPowerOf2(int x)
{
    return (x & (x - 1)) == 0;
}

// number of parity bits r needed so that 2^r >= D + r + 1
int parityBits(int D)
{
    int r = 0;
    while ((1 << r) < D + r + 1)
    {
        r++;
    }
    return r;
}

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
            if (i & p)
            {
                x ^= cw[i] - '0';
            }
        }
        cw[p] = '0' + x;
    }
    return cw.substr(1);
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

void sender(string ip, int port, int D)
{
    int n = D + parityBits(D);
    int sock = socket(AF_INET, SOCK_DGRAM, 0);

    sockaddr_in peer{};
    peer.sin_family = AF_INET;
    peer.sin_port = htons(port);
    peer.sin_addr.s_addr = inet_addr(ip.c_str());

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

        string payload;
        cout << "\n--- ENCODING ---\n";
        for (char c : msg)
        {
            string cw = encode(c, D);
            payload += cw;
            cout << "'" << c << "'  data=" << toBinary(c, D)
                 << "  codeword=" << cw << "\n";
        }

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
                int idx = (ci - 1) * n + (bp - 1);
                payload[idx] = (payload[idx] == '0') ? '1' : '0';
                cout << "Flipped bit " << bp << " of character " << ci << "\n";
            }
            else
            {
                cout << "Invalid position, sending without error.\n";
            }
        }

        sendto(sock, payload.c_str(), payload.size(), 0, (sockaddr *)&peer, sizeof(peer));
        cout << "\nSent " << payload.size() << " bytes: " << payload << "\n";
    }
    closesocket(sock);
}

void receiver(int port, int D)
{
    int n = D + parityBits(D);
    int sock = socket(AF_INET, SOCK_DGRAM, 0);

    sockaddr_in me{};
    me.sin_family = AF_INET;
    me.sin_addr.s_addr = htonl(INADDR_ANY);
    me.sin_port = htons(port);
    if (bind(sock, (sockaddr *)&me, sizeof(me)) < 0)
    {
        cout << "bind failed (port in use?)\n";
        return;
    }

    cout << "Receiver listening on UDP port " << port
         << "  Hamming(" << n << "," << D << ")\n";

    char buf[65536];
    while (true)
    {
        sockaddr_in from{};
        int fl = sizeof(from);
        int len = recvfrom(sock, buf, sizeof(buf), 0, (sockaddr *)&from, &fl);
        if (len <= 0)
        {
            break;
        }
        string payload(buf, len);

        cout << "\n=== Packet from " << inet_ntoa(from.sin_addr) << ":"
             << ntohs(from.sin_port) << " (" << len << " bytes) ===\n";
        cout << "Received bits: " << payload << "\n";
        if (len % n != 0)
        {
            cout << "Bad packet length, ignoring.\n";
            continue;
        }

        string result;
        int errors = 0;
        cout << "\n--- DECODING ---\n";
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