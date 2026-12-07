
#include <iostream>
#include <string>
using namespace std;

// a) 1. Unipolar NRZ
void unipolarNRZ(string data)
{
    cout << "\nUnipolar NRZ: ";
    for (char bit : data)
    {
        if (bit == '1')
            cout << "+V ";
        else
            cout << "0 ";
    }
}

// a) 2. Polar NRZ-L
void polarNRZ(string data)
{
    cout << "\nPolar NRZ: ";
    for (char bit : data)
    {
        if (bit == '1')
            cout << "+V ";
        else
            cout << "-V ";
    }
}

// b) 1. NRZ-I (NRZ Inverted)
void nrzInverted(string data)
{
    int level = -1;  // Initial level

    cout << "\nNRZ-I: ";
    for (char bit : data)
    {
        if (bit == '1')
            level = -level;

        cout << (level == 1 ? "+V " : "-V ");
    }
}

// b) 2. Bipolar AMI
void bipolarEncoding(string data)
{
    int lastLevel = -1;

    cout << "\nBipolar AMI: ";
    for (char bit : data)
    {
        if (bit == '0')
            cout << "0 ";
        else
        {
            lastLevel = -lastLevel;
            cout << (lastLevel == 1 ? "+V " : "-V ");
        }
    }
}

// c) 1. Manchester Encoding
void manchesterEncoding(string data)
{
    cout << "\nManchester Encoding: ";
    for (char bit : data)
    {
        if (bit == '1')
            cout << "-V +V ";
        else
            cout << "+V -V ";
    }
}

// c) 2. Differential Manchester Encoding
void differentialManchester(string data)
{
    int level = 1;  // Initial level

    cout << "\nDifferential Manchester: ";
    for (char bit : data)
    {
        if (bit == '0')
            level = -level;  // Transition at beginning

        cout << (level == 1 ? "+V " : "-V ");

        level = -level;      // Mandatory middle transition

        cout << (level == 1 ? "+V " : "-V ");
    }
}

int main()
{
    string data;

    cout << "Enter binary data: ";
    cin >> data;

    // Validate binary input
    for (char bit : data)
    {
        if (bit != '0' && bit != '1')
        {
            cout << "Invalid binary input!";
            return 0;
        }
    }

    cout << "\nInput Data: " << data << endl;

    // a) Unipolar and Polar NRZ
    unipolarNRZ(data);
    polarNRZ(data);

    // b) NRZ-I and Bipolar
    nrzInverted(data);
    bipolarEncoding(data);

    // c) Manchester and Differential Manchester
    manchesterEncoding(data);
    differentialManchester(data);

    cout << endl;
    return 0;
}
