#pragma once
// =====================================================================
//  Birthday Box — personalise everything here.
//  Keep each line of a message to about 21 characters so it fits.
//  "\n" starts a new line.
// =====================================================================

const char* NAME = "<name>";   // <-- put the birthday person's name here

// ---- DIP switch pins (other side of every switch goes to GND) --------
#define DIP1_PIN 32   // switch 1 = value 1
#define DIP2_PIN 33   // switch 2 = value 2
#define DIP3_PIN 25   // switch 3 = value 4
#define DIP4_PIN 26   // switch 4 = value 8

// ---- OLED driver ------------------------------------------------------
// 0.96" GME12864 = SSD1306 (default). For a 1.3" SH1106, uncomment:
// #define OLED_SH1106

// ---- Screen 7: Doctor's notes (rotate every 4.5 s) ---------------------
const char* DOCTOR_NOTES[] = {
  "Exams: survived.\nBirthday: earned.",
  "Future doctor,\ncurrent legend.",
  "Prescription:\nmore cake,\nless stress.",
  "Recommended dose\nof coffee:\nyes.",
  "206 bones and\nnot a single\nlazy one!",
};

// ---- Screen 11: Compliments ("<NAME>, you are ...") --------------------
const char* COMPLIMENTS[] = {
  "brilliant", "so kind", "talented", "hilarious",
  "so strong", "inspiring", "a true friend",
};

// ---- Screen 12: Birthday letter (scrolls up, wraps automatically) ------
const char* LETTER =
  "Dear <name>,\n"
  "\n"
  "Happy Birthday!\n"
  "\n"
  "To the friend who can name every bone in the body "
  "and still paint like an artist.\n"
  "\n"
  "May this year bring you calm exams, bright colours, "
  "endless coffee and every dream you are painting for yourself.\n"
  "\n"
  "Keep healing people and keep making art. "
  "The world needs both.\n"
  "\n"
  "Thanks for being an amazing friend!\n"
  "\n"
  "Cheers,\n"
  "Your friend";

const float LETTER_SPEED = 16.0;   // pixels per second

// ---- Screen 15 (all switches ON): the secret message -------------------
const char* SECRET_MESSAGE = "Trips pending...";
