# Postman Guide — Gemini API (ESP32 Project)

This guide covers how to verify your API key, check model availability, confirm rate limits,  
and send a valid `generateContent` request — before flashing anything to the ESP32.

---

## Prerequisites

- [Postman](https://www.postman.com/downloads/) installed
- A valid Gemini API key from [Google AI Studio](https://aistudio.google.com)
- API key pasted directly in the URL — **not** in the Authorization header

---

## Step 1 — List Available Models

Before sending any content request, verify which models are accessible under your API key.

**Method:** `GET`  
**URL:**

```url
https://generativelanguage.googleapis.com/v1beta/models?key=YOUR_API_KEY
```

**In Postman:**

1. Set method to `GET`
2. Paste the URL above with your key
3. Click **Send**
4. In the response, look for models where `supportedGenerationMethods` includes `generateContent`

> Only models that support `generateContent` can be used for chat — filter by this field.

---

## Step 2 — Check Rate Limits

Before selecting a model, verify its limits in Google AI Studio:

### Google AI Studio → Rate Limit tab

![Rate Limits Reference](docs/images/rate_limits_reference.png)

| Metric | Meaning                  | Required       |
|--------|--------------------------|----------------|
| RPM    | Requests per minute      | Must be > 0    |
| TPM    | Tokens per minute        | Must be > 0    |
| RPD    | Requests per day         | Must be > 0    |

> ⚠️ If RPM / TPM / RPD all show `0 / 0` — that model is unavailable on your plan.  
> Do not use it. It will return a `403` or `429` error.

**Free tier models confirmed working (Text-out):**

| Model                  | RPM | TPM  | RPD |
|------------------------|-----|------|-----|
| `gemini-3.1-flash-lite`| 15  | 250K | 500 |
| `gemini-2.5-flash-lite`| 10  | 250K | 20  |
| `gemini-2.5-flash`     | 5   | 250K | 20  |

> This project uses `gemini-3.1-flash-lite` — best free tier limits for RPM and RPD.

---

## Step 3 — Send a generateContent Request

**Method:** `POST`  
**URL:**

```url
https://generativelanguage.googleapis.com/v1beta/models/gemini-3.1-flash-lite:generateContent?key=YOUR_API_KEY
```

---

## Step 4 — Headers

In Postman, go to the **Headers** tab and add:

| Key            | Value              |
|----------------|--------------------|
| `Content-Type` | `application/json` |

> Do not add the API key in Headers. It goes in the URL only.

---

## Step 5 — Request Body

In Postman, go to **Body → raw → JSON** and paste:

```json
{
  "contents": [
    {
      "role": "user",
      "parts": [
        {
          "text": "Explain ESP32 in simple terms"
        }
      ]
    }
  ],
  "generationConfig": {
    "temperature": 0.7,
    "maxOutputTokens": 500
  }
}
```

> The `role` field is optional for single-turn requests but required for multi-turn history —  
> match the format used in the ESP32 code.

---

## Step 6 — Expected Response

A successful `200 OK` response looks like:

```json
{
  "candidates": [
    {
      "content": {
        "parts": [
          {
            "text": "ESP32 is a low-cost microcontroller with built-in WiFi and Bluetooth..."
          }
        ],
        "role": "model"
      }
    }
  ],
  "usageMetadata": {
    "promptTokenCount": 8,
    "candidatesTokenCount": 120,
    "totalTokenCount": 128
  }
}
```

> The ESP32 code extracts text from:  
> `candidates[0] → content → parts[0] → text`  
> Token counts come from `usageMetadata`.

---

## Common Errors

| Code | Cause                                           | Fix                                              |
|------|-------------------------------------------------|--------------------------------------------------|
| 400  | Malformed JSON body                             | Validate JSON — check brackets and quotes        |
| 401  | API key missing or invalid                      | Re-check key in URL                              |
| 403  | Model not enabled or quota is zero              | Switch to a model with non-zero RPM/TPM/RPD      |
| 404  | Wrong model name in URL                         | Check exact model string from Step 1 response    |
| 429  | Rate limit exceeded (too many requests)         | Wait and retry — or switch to higher-limit model |

---

## Notes

- Always run Step 1 (GET models) first when switching API keys or projects
- `gemini-3.1-flash-lite` is the recommended model — matches the ESP32 code and has the best free tier RPD (500/day)
- The Postman body format mirrors exactly what the ESP32 sends — test here first before debugging on hardware
