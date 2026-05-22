//================================================================//
//              ESP32 Gemini AI Chatbot                           //
//              Model  : gemini-3.1-flash-lite                    //
//              Author : Your Name                                //
//================================================================//

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <WiFiClientSecure.h>

//----------------------------------------------------------------//
//  Configuration                                                  //
//----------------------------------------------------------------//

const char* key = "";         // Gemini API key
const char* URL = "https://generativelanguage.googleapis.com/v1beta/models/gemini-3.1-flash-lite:generateContent?key=";

const int   maxOutputTokens = 2000; // Max tokens Gemini can reply with
const float temperature     = 0.7;  // Creativity level (0.0 = strict, 1.0 = creative)

//----------------------------------------------------------------//
//  Runtime Variables                                              //
//----------------------------------------------------------------//

String ssid     = ""; // WiFi name entered at runtime
String password = ""; // WiFi password entered at runtime
String req      = ""; // User question
String History  = ""; // Conversation history (resets every 10 questions)

int trial = 0;        // WiFi connection attempt counter

//================================================================//
//  FUNCTION : waitForLine                                         //
//  PURPOSE  : Reads a full line from Serial Monitor              //
//  RETURNS  : Non-empty trimmed string                           //
//================================================================//

String waitForLine()
{
  String input = "";

  while (true)                            // Spin forever until input received
  {
    while (Serial.available() > 0)        // Process bytes only when available
    {
      char c = Serial.read();             // Read one byte at a time

      if (c == '\n')                      // Newline signals end of input
      {
        input.trim();                     // Remove whitespace and carriage returns

        if (input.length() > 0)
        {
          return input;                   // Return valid input
        }
        else
        {
          input = "";                     // Ignore blank lines and wait again
        }
      }
      else if (input.length() < 500)     // Cap input at 500 characters
      {
        input += c;
      }
      // Characters beyond 500 are silently dropped
    }
  }
}

//================================================================//
//  FUNCTION : autoJson                                            //
//  PURPOSE  : Safely encodes a String into a JSON string value   //
//             Handles special characters and escape sequences     //
//  RETURNS  : JSON-encoded string with surrounding quotes        //
//================================================================//

String autoJson(String text)
{
  DynamicJsonDocument doc(600);
  doc["v"] = text;

  String result;
  serializeJson(doc["v"], result); // Serialize only the value, not the whole object

  return result;
}

//================================================================//
//  FUNCTION : Display_Tokens                                      //
//  PURPOSE  : Parses and prints token usage from Gemini response  //
//================================================================//

void Display_Tokens(String response)
{
  DynamicJsonDocument doc(8192);
  deserializeJson(doc, response);

  int InputTokens  = doc["usageMetadata"]["promptTokenCount"];
  int OutputTokens = doc["usageMetadata"]["candidatesTokenCount"];
  int TotalTokens  = doc["usageMetadata"]["totalTokenCount"];

  Serial.println("");
  Serial.println("-----------------------------");
  Serial.println("         Token Usage         ");
  Serial.println("-----------------------------");
  Serial.printf( "  Prompt     : %d\n", InputTokens);
  Serial.printf( "  Output     : %d\n", OutputTokens);
  Serial.printf( "  Total      : %d\n", TotalTokens);
  Serial.println("-----------------------------");
}

//================================================================//
//  FUNCTION : Update_History                                      //
//  PURPOSE  : Appends user and model messages to History string   //
//             Resets history after 10 exchanges to save memory    //
//================================================================//

void Update_History(String User_res, String Model_ans)
{
  static int history_count = 0; // Persists between calls

  // Append user message
  History += "{\"role\":\"user\",\"parts\":[{\"text\":" + User_res + "}]},";

  // Append model reply
  History += "{\"role\":\"model\",\"parts\":[{\"text\":" + autoJson(Model_ans) + "}]},";

  history_count++;

  if (history_count >= 10)         // Reset after 10 questions to free memory
  {
    History       = "";
    history_count = 0;

    Serial.println("");
    Serial.println("  History cleared after 10 questions.");
  }
}

//================================================================//
//  SETUP                                                          //
//  Runs once on boot                                              //
//  Handles Serial init and WiFi connection                        //
//================================================================//

void setup()
{
  Serial.begin(115200);
  while (!Serial);               // Wait for Serial Monitor to open

  WiFi.mode(WIFI_STA);          // Set ESP32 as WiFi station (client)
  WiFi.disconnect();             // Clear any saved connections

  //-- Get WiFi credentials from user --//
  Serial.println("Enter WiFi SSID:");
  ssid = waitForLine();

  Serial.println("Enter WiFi Password:");
  password = waitForLine();

  //-- Begin connection --//
  WiFi.begin(ssid.c_str(), password.c_str());
  Serial.print("Connecting to ");
  Serial.print(ssid);

  while (WiFi.status() != WL_CONNECTED)
  {
    delay(1000);
    Serial.print("....");
    trial++;

    if (trial >= 10)             // Restart ESP32 after 10 failed attempts
    {
      Serial.println("");
      Serial.println("Connection failed. Restarting...");
      ESP.restart();
    }
  }

  trial = 0;                     // Reset counter after successful connection

  Serial.println(" Connected!");
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());
}

//================================================================//
//  LOOP                                                           //
//  Runs repeatedly                                                //
//  Handles user input, API request, and response display          //
//================================================================//

void loop()
{
  req = "";

  Serial.println("");
  Serial.println("=================================");
  Serial.println("  Ask Your Question:");
  Serial.println("=================================");

  req = waitForLine();           // Get question from Serial Monitor
  req = autoJson(req);           // Encode question for JSON payload

  Serial.println("");
  Serial.print("  You : ");
  Serial.println(req);

  //-- Setup HTTPS with SSL bypass --//
  WiFiClientSecure client;
  client.setInsecure();          // Skip SSL certificate verification

  HTTPClient https;

  String fullURL = String(URL) + String(key); // Build full API URL

  if (https.begin(client, fullURL))
  {
    https.addHeader("Content-Type", "application/json");
    https.setTimeout(150000);    // 150 second timeout for long responses

    //-- Build JSON payload with history and new question --//
    String payload = "{\"contents\":["
                     + History
                     + "{\"role\":\"user\",\"parts\":[{\"text\":"
                     + req
                     + "}]}],\"generationConfig\":{\"maxOutputTokens\":"
                     + String(maxOutputTokens)
                     + ",\"temperature\":"
                     + String(temperature)
                     + "}}";

    int httpCode = https.POST(payload); // Send POST request to Gemini

    //-- Handle successful response --//
    if (httpCode == HTTP_CODE_OK || httpCode == HTTP_CODE_MOVED_PERMANENTLY)
    {
      String response = https.getString(); // Raw JSON response from Gemini

      DynamicJsonDocument doc(32768);
      deserializeJson(doc, response);

      // Extract answer text from nested JSON structure
      String Answer = doc["candidates"][0]["content"]["parts"][0]["text"];

      Answer.trim();

      //-- Clean Markdown formatting from Gemini response --//
      Answer.replace("**",  "");     // Remove bold markers
      Answer.replace("*",   "");     // Remove italic markers
      Answer.replace("###", "");     // Remove heading 3
      Answer.replace("##",  "");     // Remove heading 2
      Answer.replace("#",   "");     // Remove heading 1
      Answer.replace("---", "-----");// Keep dividers readable
      Answer.replace("`",   "");     // Remove code ticks
      Answer.replace("\\n", "\n");   // Convert to real newlines
      Answer.replace("\\t", "\t");   // Convert to real tabs

      //-- Print answer to Serial Monitor --//
      Serial.println("");
      Serial.println("  Gemini :");
      Serial.println("---------------------------------");
      Serial.println(Answer);

      Display_Tokens(response);      // Show token usage
      Update_History(req, Answer);   // Save to conversation history
    }

    //-- Handle failed response --//
    else
    {
      Serial.println("");
      Serial.printf("  Request failed. HTTP code: %d | Error: %s\n",httpCode,https.errorToString(httpCode).c_str());
    }

    https.end(); // Close connection
  }

  //-- Handle connection failure --//
  else
  {
    Serial.println("  Unable to connect to Gemini API.");
  }
}

//================================================================//
//  END OF FILE                                                    //
//================================================================//
