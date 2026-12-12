[Español](SECURITY.md) · **English**

# Security

Canopilot drives 220 V relays and a CO₂ valve. There are two kinds of problems that are reported in private:

- **Physical safety:** a fault that could open the CO₂ valve, leave a load on when it should not be, or
  bypass an interlock (irrigation, the CO₂ valve guard).
- **Cybersecurity:** access to the master's API or web UI without the password, code execution on a node,
  credential leaks (WiFi, Telegram, OTA).

## How to report

Use **"Report a vulnerability"** in the *Security* tab of the repository on GitHub or write to
**contacto@canopilot.com**. Do not open a public issue.

Include the version or commit you use, the hardware, how to reproduce it, and what could happen. You will get a response as
soon as possible, and the fix is published together with a note that explains the risk.

## Before installing it

- Canopilot **does not replace** an independent CO₂ alarm or a thermal breaker: see [Safety](README.en.md#safety) in
  the README.
- On a new installation, the user is `admin` and the password is `canopilot`, already active. Change it under
  Settings → Access before enabling remote access. Existing installations keep their access settings, including
  disabled passwords.
- The master's web UI runs over HTTP. Use a VPN for remote access and keep the master off the public internet.
- The master's API rejects changes sent by another page: a foreign site open in the same browser cannot drive the
  master even when the browser holds your password.
- The configuration backup and the `estado\` folder of the PC master hold the Telegram token and the password:
  keep them private.

## The nodes' network

The nodes trust the WiFi network they are on. Until that changes, treat that network as part of the system:

- **Each node's web page asks for no password.** It is the same page the master uses to read and command, so
  anyone on that network can switch outputs, open the CO₂ valve and raise its «CO2 tope por hora» (up to 3600 s).
  The 30 s pulse limit and the hourly cap still apply, but anyone can change them from that page.
- **The firmware flashed from the site has no over-the-air (OTA) update password**, because a password written
  into a public binary would protect nothing. The signature protects it: it only accepts programs signed by the
  project, so someone on your network can at most flash another program published for the same chip: another
  version, an older one included, or another node type's, which drives other pins. Site firmware from before the
  «Update to» button does not check signatures: until you update it, anyone on the network can flash another one.
- **If it cannot join your WiFi, the node starts its own network** so you can give it another one. With the site's
  firmware that network's password is `canopilot`, which is public: someone nearby can reach its web page while it
  lasts.

What to do: put the nodes and the master on a WiFi used only for the grow (the router's guest network or a
separate one), with its own password and no ports open to the internet. And keep an independent CO₂ alarm that does
not depend on this network.
