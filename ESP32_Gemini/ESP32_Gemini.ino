#include <Arduino.h>
#include <WiFi.h>             //ESP32 wifi
#include <HTTPClient.h>       //http request
#include <ArduinoJson.h>      //Json handel
#include <WiFiClientSecure.h> //HTTPS SSL fix

const char* key = "";         //Gemini key
const char* URL = "https://generativelanguage.googleapis.com/v1beta/models/gemini-3.1-flash-lite:generateContent?key=";

const int maxOutputTokens = 2000; //max token to output
const float temperature = 0.7;    //set level of creativity

String ssid     = ""; //User runtime wifi name
String password = ""; //User runtime wifi password
String req      = ""; //req variable
String History  = ""; //for Chat Memory (Reset every 10 Q)

int trial = 0;

///---------Function for serial monitor input----------///

String waitForLine()
{
  String input = ""; //input variable for serial monitor

  while (true) //outer loop — keeps spinning forever
  {
    while (Serial.available() > 0) //inner loop — runs only when bytes exist
    {
      char c = Serial.read(); //read the serial buffer byte by byte

      if (c == '\n') //check newline FIRST, before anything else
      {
        input.trim(); //remove \n & \r & spaces

        if (input.length() > 0)
        {
          return input; //if not empty — return
        }
        else
        {
          input = ""; //if empty after trim — reset and wait again
        }
      }

      else if (input.length() < 500) //only append if NOT a newline AND under limit
      {
        input += c; //append character to input
      }

      //characters beyond 500 are silently dropped
      //but newline is still caught above, so return works correctly
    }
  }
}

///---------Json Format handler----------///

String autoJson(String text)
{
  DynamicJsonDocument doc(600); //Creates JSON document with 600 bytes RAM allocation

  doc["v"] = text;

  String result;

  serializeJson(doc["v"], result); //serializes just the string value

  return result;
}

//-----------Display Tokens Used by Gemini----------//

void Display_Tokens(String response)
{
  DynamicJsonDocument doc(8192); //Allocate a JSON document with 8192 bytes of memory

  deserializeJson(doc, response); //Parse the raw JSON string received from Gemini API

  int InputTokens  = doc["usageMetadata"]["promptTokenCount"];     //prompt tokens used
  int OutputTokens = doc["usageMetadata"]["candidatesTokenCount"]; //output text tokens used
  int TotalTokens  = doc["usageMetadata"]["totalTokenCount"];      //total tokens used

  Serial.println("");
  Serial.println(" Token Usage ");

  Serial.printf("Prompt     : %d\n", InputTokens);
  Serial.printf("Output     : %d\n", OutputTokens);
  Serial.printf("Total      : %d\n", TotalTokens);
}

//----------History Manager----------//

void Update_History(String User_res, String Modal_ans)
{
  static int history_count = 0; //static means the value does not reset when function ends

  //Append history
  History += "{\"role\":\"user\",\"parts\":[{\"text\":" + User_res + "}]},";

  History += "{\"role\":\"model\",\"parts\":[{\"text\":" + autoJson(Modal_ans) + "}]},";

  history_count++;

  if (history_count >= 10) //History limit set to 10 then reset
  {
    History       = ""; //Reset history to save memory
    history_count = 0;  //Reset counter

    Serial.println("");
    Serial.println("History is RESET (10 Question limit)");
  }
}

//================================================================//
//  SETUP                                                          //
//================================================================//

void setup()
{
  Serial.begin(115200); //Start Serial Monitor

  while (!Serial); //Wait until Serial Monitor is ready

  WiFi.mode(WIFI_STA); //Set ESP32 to station (client) mode

  WiFi.disconnect(); //Clear any previous connections

  //Get SSID from user
  Serial.println("Enter WiFi SSID:");

  ssid = waitForLine();

  //Get password from user
  Serial.println("Enter WiFi Password:");

  password = waitForLine();

  //Start WiFi connection
  WiFi.begin(ssid.c_str(), password.c_str());

  Serial.print("Connecting to ");
  Serial.print(ssid);

  while (WiFi.status() != WL_CONNECTED) //Wait until connected
  {
    delay(1000);

    Serial.print("....");

    trial++;

    if (trial >= 10) //10 second limit before restart
    {
      Serial.println("Connection FAIL. Restarting...");

      ESP.restart(); //Restart the ESP32
    }
  }

  trial = 0; //Reset counter after successful connection

  Serial.println(" Connected!");

  Serial.print("IP Address: ");

  Serial.println(WiFi.localIP());
}

//================================================================//
//  LOOP                                                           //
//================================================================//

void loop()
{
  req = ""; //Question asked by user stored in this variable

  Serial.println("");

  Serial.println("Ask Your Question: ");

  req = waitForLine(); //Call function

  req = autoJson(req); //Call function

  Serial.println("");

  Serial.println("Your Question Asked: ");

  Serial.print(req);

  WiFiClientSecure client; //Create secure client for HTTPS

  client.setInsecure(); //Skip SSL certificate verification

  HTTPClient https; //Create an HTTPClient object to manage the HTTPS request

  String fullURL = String(URL) + String(key); //Build the full URL

  //-----Gemini connect-----//

  if (https.begin(client, fullURL)) //POST REQUEST url
  {
    https.addHeader("Content-Type", "application/json"); //Tell server we are sending JSON

    https.setTimeout(150000); //150 seconds — enough for long Gemini responses

    //-----Payload Body-----//

    String payload = "{\"contents\":["
                     + History
                     + "{\"role\":\"user\",\"parts\":[{\"text\":"
                     + req
                     + "}]}],\"generationConfig\":{\"maxOutputTokens\":"
                     + String(maxOutputTokens)
                     + ",\"temperature\":"
                     + String(temperature)
                     + "}}";

    int httpCode = https.POST(payload); //Send the POST request with the JSON payload

    //-----Success case 200 & 301-----//

    if (httpCode == HTTP_CODE_OK || httpCode == HTTP_CODE_MOVED_PERMANENTLY)
    {
      String response = https.getString(); //Retrieve the full response body

      DynamicJsonDocument doc(32768); //Allocate 32768 bytes for the response

      deserializeJson(doc, response); //Parse the JSON response

      //Navigate nested JSON to extract the answer text

      String Answer = doc["candidates"][0]["content"]["parts"][0]["text"];

      Answer.trim();

      Serial.println("");

      Serial.println("Your Answer:");

      Serial.println("");

      Serial.println(Answer); //Raw answer 

      Display_Tokens(response); //Call function

      Update_History(req, Answer); //Call function
    }

    //-----Fail case-----//

    else
    {
      Serial.println("");

      Serial.printf("[HTTPS] Failed, HTTP code: %d | Error: %s\n",httpCode,https.errorToString(httpCode).c_str());
    }

    https.end(); //Disconnect
  }

  //-----Gemini failed to connect-----//

  else
  {
    Serial.println("[HTTPS] Unable to connect");
  }
}