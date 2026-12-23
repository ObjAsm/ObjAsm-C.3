# NetCom HTTP Server

A small HTTP and HTTPS server that shows how to build a server with the NetCom framework. It runs in a window that shows what happens: requests, connections, data and an activity log.

## Quick start

1. Build the project with `Make.cmd` (or with F5 in ADE).
2. Start `NetComHttpServer.exe`. The server starts at once.
3. Open <http://127.0.0.1:8080/> in a browser, or use *File / Open in browser*.

For HTTPS, use *Server / Create test certificate* once. Then open <https://127.0.0.1:8443/>. The program asks if Windows should trust the certificate for your user account. If you choose *No*, HTTPS works too, but the browser shows a warning, because no authority vouches for the certificate.

## What it does

| Address | Method | Answer |
|---|---|---|
| `/time` | GET | Current local time as text |
| `/status` | GET | Counters of the server as JSON |
| `/form` | POST | A page that shows the fields of the submitted form |
| all others | GET | The file from the web folder. A folder is answered with its `index.html` |

- HTTP/1.1 with keep-alive: a connection stays open for more requests. HTTP/1.0 clients work too.
- Requests can arrive in any number of parts, and several requests can arrive at once.
- HTTPS with TLS 1.2 and TLS 1.3. TLS 1.3 needs Windows 11 or Windows Server 2022; older versions use TLS 1.2.
- Files of any size are sent in blocks, so a large download needs little memory.
- Only the web folder is reachable. `..`, drive letters, links that lead outside, hidden files and names that begin with a dot are answered with 404.

Not included: logins, uploads, compression, partial downloads, HTTP/2, IPv6.

## Settings

*Server / Settings* changes the ports, the web folder (default `www` next to the executable), the time after which idle connections are closed, and who can connect. By default only this PC can connect. The settings are stored in `NetComHttpServer.ini` next to the executable.

If you allow other PCs, Windows Firewall asks for permission. All files in the web folder can then be read by everyone in the network.

## Files

| File | Content |
|---|---|
| `NetComHttpServer_Protocol.inc` | The server: `HttpProtocol` and its descendant `HttpsProtocol`. It does not depend on the window |
| `NetComHttpServer_Main.inc` | The window, start and stop |
| `NetComHttpServer_Settings.inc` | Settings and settings dialog |
| `NetComHttpServer_AboutDlg.inc` | About dialog |
| `CreateTestCertificate.ps1` | Creates the test certificate in the certificate store of the current user |
| `www` | Example web pages |

## Adding your own address

Create a descendant of `HttpProtocol`, or extend `HttpProtocol.OnRequest`:

```asm
  invoke StrCompA, [xdi].HTTP_CONN.pPath, $OfsCStrA("/hello")
  .if eax == 0
    OCall xsi.SendPage, xbx, 200, offset szMimeText, $OfsCStrA("Hello!"), 6
    ExitMethod
  .endif
```

`HTTP_CONN` contains the parsed request: method, path, query and body. `SendPage` sends generated content up to 14 KB, `SendFile` sends a file and `SendError` sends an error page. The method runs in a worker thread of NetCom, so it must not touch the window.

## Certificate messages in the log

*(client does not trust the certificate)* means that the browser refused the certificate and closed this connection. Browsers open several connections at once. If the certificate is not trusted, only the connection for which you accepted the warning is used, the others end with this message. The page is complete anyway, and the data is encrypted. To get rid of it, use *Server / Create test certificate* again, choose *Yes* and restart the browser. Failed handshakes are not counted as requests.

## Limits

They are constants at the top of `NetComHttpServer_Protocol.inc`: 8 KB for the header, 1000 characters for the address, 16 KB for the body. Larger requests get status 431, 414 or 413. Bodies with `Transfer-Encoding: chunked` get status 501.

## Removing the test certificate

Start `certmgr.msc`, open *Personal / Certificates* and delete *ObjAsm HTTP Server*. If you trusted the certificate, delete it in *Trusted Root Certification Authorities / Certificates* too. Windows also keeps a copy in *Intermediate Certification Authorities / Certificates*. It has no effect and can be deleted as well.
