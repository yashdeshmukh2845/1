// ============================================================================
// Experiment 1: Line Coding Schemes (Unipolar NRZ, Polar NRZ, NRZ-I,
//               Bipolar AMI, Manchester, and Differential Manchester)
// ============================================================================
// Line coding converts digital binary data (0s and 1s) into digital voltage
// signals for transmission over a physical medium (cable/wire).

#include <iostream> // For standard console input/output (cin, cout)
#include <vector>   // For dynamic array to store arbitrary number of input bits
using namespace std;

// ----------------------------------------------------------------------------
// 1. Unipolar NRZ (Non-Return to Zero):
//    Uses only ONE polarity (positive voltage for bit 1, zero voltage for bit 0).
//    "NRZ" means the signal stays constant for the entire bit duration and does
//    not return to 0V in the middle of a bit.
// ----------------------------------------------------------------------------
void unipolarNRZ(vector<int> bits) {
    cout << "\nUnipolar NRZ Encoding:\n";
    for (int b : bits)
        // Bit 1 -> High (+V, represented as "1"), Bit 0 -> Zero (0V, "0")
        cout << (b == 1 ? "1 " : "0 ");
    cout << endl;
}

// ----------------------------------------------------------------------------
// 2. Polar NRZ (NRZ-L / NRZ-Level):
//    Uses TWO opposite voltage levels (+V and -V) to avoid DC baseline drift
//    better than Unipolar. Here: bit 1 -> +1 (+V), bit 0 -> -1 (-V).
// ----------------------------------------------------------------------------
void polarNRZ(vector<int> bits) {
    cout << "\nPolar NRZ Encoding:\n";
    for (int b : bits)
        // Bit 1 -> +1 voltage level, Bit 0 -> -1 voltage level
        cout << (b == 1 ? "+1 " : "-1 ");
    cout << endl;
}

// ----------------------------------------------------------------------------
// 3. NRZ-I (Non-Return to Zero Inverted):
//    Information is encoded in TRANSITIONS rather than absolute voltage levels:
//    - Bit 1 causes a signal inversion (transition: +1 <-> -1).
//    - Bit 0 causes NO change (voltage stays at the previous level).
//    This helps synchronization during long runs of 1s.
// ----------------------------------------------------------------------------
void nrzI(vector<int> bits) {
    cout << "\nNRZ-I Encoding:\n";
    int level = -1; // Initial assumed line voltage level before the first bit (-1)

    for (int b : bits) {
        if (b == 1)
            level = -level; // Invert voltage level on bit 1; keep same on bit 0
        cout << (level == 1 ? "+1 " : "-1 ");
    }
    cout << endl;
}

// ----------------------------------------------------------------------------
// 4. Bipolar AMI (Alternate Mark Inversion):
//    Uses THREE voltage levels (+1, 0, -1):
//    - Bit 0 is always represented by 0V ("0").
//    - Bit 1 ("mark") alternates polarity between +1 and -1 on successive 1s.
//    Alternating 1s eliminate the DC component and allow basic error detection.
// ----------------------------------------------------------------------------
void bipolarAMI(vector<int> bits) {
    cout << "\nBipolar AMI Encoding:\n";
    int last = -1; // Tracks polarity of previous '1' bit so next '1' flips to +1 first

    for (int b : bits) {
        if (b == 0)
            cout << "0 "; // Zero voltage for bit 0
        else {
            last = -last; // Alternate between +1 and -1 for every bit 1
            cout << (last == 1 ? "+1 " : "-1 ");
        }
    }
    cout << endl;
}

// ----------------------------------------------------------------------------
// 5. Manchester Encoding (IEEE 802.3 / Ethernet convention shown here):
//    Self-clocking code: EVERY bit period has a transition right in the middle,
//    split into two half-bit intervals:
//    - Bit 0 -> High-to-Low transition ("10": first half +V, second half 0/-V)
//    - Bit 1 -> Low-to-High transition ("01": first half 0/-V, second half +V)
// ----------------------------------------------------------------------------
void manchester(vector<int> bits) {
    cout << "\nManchester Encoding:\n";
    for (int b : bits)
        // Each bit outputs 2 half-bit symbols showing the mid-bit transition
        cout << (b == 0 ? "10 " : "01 ");
    cout << endl;
}

// ----------------------------------------------------------------------------
// 6. Differential Manchester Encoding:
//    Self-clocking AND differential: ALWAYS transitions in the middle of each
//    bit for clock recovery, while the bit value decides the START of the bit:
//    - Bit 0 -> Transition at the START of the bit period (inverts level first).
//    - Bit 1 -> NO transition at the start of the bit period (keeps same level).
//    Note: Because of the guaranteed mid-bit transition, 'level' always flips
//    at the end of each bit so the next bit starts from the new half-bit state.
// ----------------------------------------------------------------------------
void differentialManchester(vector<int> bits) {
    cout << "\nDifferential Manchester Encoding:\n";
    int level = 1; // Current starting signal level (+1 -> outputs "10", -1 -> outputs "01")

    for (int b : bits) {
        if (b == 0)
            level = -level; // Bit 0 adds an extra transition at the start of the bit interval

        // Output the two halves of the current bit ("10" = High->Low, "01" = Low->High)
        cout << (level == 1 ? "10 " : "01 ");
        level = -level; // Mid-bit transition leaves the line at the opposite level for next bit
    }
    cout << endl;
}

// ----------------------------------------------------------------------------
// Main Function: Reads bit sequence from user and runs all 6 encoding schemes.
// ----------------------------------------------------------------------------
int main() {
    int n;

    // Ask user how many binary digits will be entered
    cout << "Enter number of bits: ";
    cin >> n;

    // Create a vector of size n to hold the input bits (each 0 or 1)
    vector<int> bits(n);

    // Read space-separated bits (e.g., 1 0 1 1 0 0 1)
    cout << "Enter binary data: ";
    for (int i = 0; i < n; i++)
        cin >> bits[i];

    // Apply and display every line encoding technique on the same input stream
    unipolarNRZ(bits);
    polarNRZ(bits);
    nrzI(bits);
    bipolarAMI(bits);
    manchester(bits);
    differentialManchester(bits);

    return 0;
}



/*
================================================================================
EXPERIMENT MAPPING (from CN_List of experiments.pdf)
================================================================================
Experiment 1:
Write a program in C++/JAVA to implement -
  a. Unipolar NRZ, Polar
  b. NRZ, NRZ Inverted, Bipolar Encoding
  c. Manchester Encoding and Differential Manchester Encoding.


================================================================================
HOW TO COMPILE AND RUN
================================================================================
Compile (Windows / MinGW g++):
  g++ unipolar_polar_manchester_graphs.cpp -o unipolar_polar_manchester_graphs.exe

Run:
  .\unipolar_polar_manchester_graphs.exe


================================================================================
SMART SAMPLE EXAMPLE & TEST CASES
================================================================================
Note: Enter bits separated by spaces (since `cin >> bits[i]` reads integers).

--- Test Case 1: Mixed bit pattern with consecutive 0s, consecutive 1s, and transitions ---
Input:
  Enter number of bits: 8
  Enter binary data: 0 1 0 0 1 1 1 0

Expected Output:
  Unipolar NRZ Encoding:
  0 1 0 0 1 1 1 0

  Polar NRZ Encoding:
  -1 +1 -1 -1 +1 +1 +1 -1

  NRZ-I Encoding:
  -1 +1 +1 +1 -1 +1 -1 -1
  (Starts at -1; bit 0 keeps -1, bit 1 flips to +1, next two 0s stay +1,
   three 1s alternate -1/+1/-1, last 0 stays -1)

  Bipolar AMI Encoding:
  0 +1 0 0 -1 +1 -1 0
  (All 0s are 0; successive 1s alternate +1, -1, +1, -1)

  Manchester Encoding:
  10 01 10 10 01 01 01 10
  (Every 0 -> 10 [High-to-Low], every 1 -> 01 [Low-to-High])

  Differential Manchester Encoding:
  01 10 10 10 01 10 01 01
  (Starts with level=+1: bit 0 flips to -1 -> outputs 01, mid-bit flips to +1;
   bit 1 keeps +1 -> outputs 10, mid-bit flips to -1; next two 0s each flip -1
   back to +1 -> output 10, then mid-bit flips to -1; etc.)

--- Test Case 2: All Zeros (tests clock-synchronization edge case) ---
Input:
  Enter number of bits: 4
  Enter binary data: 0 0 0 0
Expected Output:
  Unipolar NRZ: 0 0 0 0
  Polar NRZ:    -1 -1 -1 -1
  NRZ-I:        -1 -1 -1 -1  (no transitions - loses clock sync in real hardware)
  Bipolar AMI:  0 0 0 0
  Manchester:   10 10 10 10
  Diff Manch:   01 01 01 01  (transitions at every start & mid-bit)

--- Test Case 3: All Ones (tests alternating inversion) ---
Input:
  Enter number of bits: 4
  Enter binary data: 1 1 1 1
Expected Output:
  Unipolar NRZ: 1 1 1 1
  Polar NRZ:    +1 +1 +1 +1
  NRZ-I:        +1 -1 +1 -1
  Bipolar AMI:  +1 -1 +1 -1
  Manchester:   01 01 01 01
  Diff Manch:   10 01 10 01


================================================================================
ALGORITHM
================================================================================
A. Main Program Algorithm
1. Start the program.
2. Read the total number of bits n from the user.
3. Read n binary digits (0 or 1) into the vector bits.
4. Call unipolarNRZ(bits), polarNRZ(bits), nrzI(bits), bipolarAMI(bits),
   manchester(bits), and differentialManchester(bits) in sequence.
5. Terminate the program.

B. Line Encoding Algorithms
1. Unipolar NRZ:
   a. For each bit b in bits:
      - If b == 1, output "1".
      - Else, output "0".
2. Polar NRZ:
   a. For each bit b in bits:
      - If b == 1, output "+1".
      - Else, output "-1".
3. NRZ-I (NRZ Inverted):
   a. Initialize level = -1.
   b. For each bit b in bits:
      - If b == 1, invert level (level = -level).
      - Output "+1" if level == 1, else "-1".
4. Bipolar AMI:
   a. Initialize last = -1.
   b. For each bit b in bits:
      - If b == 0, output "0".
      - Else, invert last (last = -last) and output "+1" if last == 1, else "-1".
5. Manchester:
   a. For each bit b in bits:
      - If b == 0, output "10".
      - Else, output "01".
6. Differential Manchester:
   a. Initialize level = 1.
   b. For each bit b in bits:
      - If b == 0, invert level (level = -level) to create a start-of-bit transition.
      - Output "10" if level == 1, else "01".
      - Invert level (level = -level) to reflect the mandatory mid-bit transition.
*/
