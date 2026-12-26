# Native API client — Lumino 2.4.51 branch (lumWebsite external plug-in)

The matching `lumWebsite` native package must be installed via LPM (ABI v5). This interface originated in 2.3-dev2 and remains a development preview.

```lmno
addm //lumlan//
addm //lumWebsite// as //lw//
lumlan.init()
lw.init()
var msg:(any)=lw.setNewAPI("https://example.com/")
msg.api.SetTimeout(10)
var result:(any)=msg.api.GetContent()
lumlan.cprint(msg.api.GetStatus(),"\n")
msg.api.Close()
```

Each handle is independent. All 25 public method names are implemented:

| Method | Behavior |
|---|---|
| GetContent() | GET |
| WriteContent(data) | POST |
| SetContent(data) | PUT |
| UpdateContent(data) | PATCH |
| RemoveContent() | DELETE |
| GetHead() | HEAD, returns headers |
| GetOptions() | OPTIONS |
| GetStatus() | Last HTTP status (0 before a response) |
| GetHeaders() | Response header dictionary |
| GetHeader(name) | Case-insensitive response header or VOID |
| SetHeader(name,value) | Set request header |
| RemoveHeader(name) | Remove request header |
| ClearHeaders() | Clear request headers |
| GetURL() | Current URL |
| SetURL(url) | Change URL, clear headers/cookies/response |
| GetTimeout() | Seconds |
| SetTimeout(seconds) | 0.001–300 seconds |
| GetRawContent() | Last response bytes |
| GetCookies() | Explicit request cookies |
| SetCookie(name,value) | Set explicit request cookie |
| RemoveCookie(name) | Remove explicit request cookie |
| ClearCookies() | Clear explicit request cookies |
| GetResponseTime() | Seconds |
| IsSuccess() | Status in 200–299 |
| Close() | Close handle |

JSON dictionaries, lists, tuples, strings, bools, arbitrary-precision integers and finite floats are supported. Data strings are sent as UTF-8 text, bytes as binary, other values as JSON. Response JSON becomes Lumino values; text is returned as UTF-8 bytes interpreted as text, binary becomes `bytes`. HTTP error statuses are returned rather than thrown; network failures raise an error. Requests and responses are limited to 10 MiB. HTTPS validates certificates using the platform TLS implementation (WinHTTP on Windows, libcurl on Linux); redirects are disabled, credentials in URLs and fragments are rejected. Header names/values and URL syntax are ASCII in this preview (percent-encode URL characters). Managed HTTP framing headers cannot be overridden. Cookies are explicitly managed; automatic Set-Cookie processing and full cookie-jar semantics from 2.2 are not implemented. Changing URL clears all request headers and cookies, even within the same origin. Do not use this preview as a production HTTP client without additional validation. Windows TLS and API integration are subject to CI and system verification.
