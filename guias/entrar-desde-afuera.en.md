[Español](entrar-desde-afuera.md) · **English**

# Getting in from outside home

The master's web works on your home network. To open it from your phone on mobile data or from another house, you
need a way in from outside. Canopilot uses **Tailscale**: a private network between your devices, free for personal
use. It opens no ports on the router and works even if your internet provider gives you no public IP (CGNAT).

![The phone and the master, with Tailscale and the same account, see each other over a private network without opening router ports; the ESP32-S3 master only works from home](img/tailscale.en.svg)

| Master | From outside |
|---|---|
| Windows PC | yes, with Tailscale on the PC |
| Linux (Raspberry Pi) | yes, with Tailscale on the Pi |
| ESP32-S3 | no: home only |

The ESP32 can't run Tailscale. If you want to get in from outside, the master has to be a PC or a Pi
([Assembling the master](armar-el-master.en.md)).

## 1. On the phone

Install the **Tailscale** app (Play Store or App Store) and sign in with an account (Google, Microsoft, Apple or
GitHub). All your devices have to sign in with **the same account**.

## 2. On the master

### Raspberry Pi or Linux

When installing, add `--tailscale`:

```
sudo ./instalar.sh --datos /mnt/usb/canopilot --tailscale
```

A link shows up: open it on the phone or the PC and accept with your account. If the master was already installed,
running the installer again with `--tailscale` doesn't touch the config or the data.

### Windows PC

Download Tailscale from [tailscale.com/download](https://tailscale.com/download), install it and sign in with your
account. The master's installer already lets the web in from Tailscale (a firewall rule).

**Connect without anyone signing in:** right-click the Tailscale icon, next to the clock →
**Preferences → Run unattended**. Without it, after a power cut the PC turns on and the master runs, but Tailscale
doesn't connect until someone signs in to Windows, and it won't open from outside.

## 3. Open the web

With the Tailscale app on, on the phone open:

```
http://<ip-de-tailscale-del-master>:8080/cp/
```

`<ip-de-tailscale-del-master>` is the master's Tailscale IP: it starts with `100.`. It's in the app, in the device list, next to the master's name. The web asks
for the same password as at home.

**Test:** turn off the phone's WiFi, stay on mobile data and open that address: Status opens.

## 4. The web as an app (optional)

Installing the web as an app on the phone ("Add to home screen") needs https. Tailscale provides it with
`tailscale serve`:

1. on the master, run `tailscale serve --bg 8080`:
   - on the Windows PC, in PowerShell (if it was open before you installed Tailscale, close it and open it again);
   - on the Pi, with `sudo` in front. If you installed with `--tailscale`, the installer already tried it;
2. the first time, Tailscale shows a link to enable Serve on your network and waits. Open it, accept with your
   account and the command carries on by itself;
3. when it's done it shows the address `https://<master>.<your-tailnet>.ts.net`. It keeps running, also after a
   restart.

Open that address with `/cp/` at the end, and from the browser menu, **Add to home screen** (on iPhone, from
Safari: **Share › Add to Home Screen**).

**Test:** on mobile data, the Canopilot icon opens Status without the browser bar.

## Good to know

- Only devices on your Tailscale account get in. The web still asks for its password: change the factory one
  ([Assembling the master › Stage C](armar-el-master.en.md#stage-c--settings-and-backup)).
- Tailscale expires each device's access after 180 days. For the master: at
  [login.tailscale.com/admin/machines](https://login.tailscale.com/admin/machines), in the master's (⋯) menu,
  **Disable key expiry**. On the phone, when it expires, the app asks you to sign in again with your account.
- If the master is off or the internet at home is down, it won't open from outside. The nodes keep going
  ([What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md)).

## Keep reading

- [Assembling the master](armar-el-master.en.md).
- [master README](../recipes/master/README.en.md).
- [All guides](README.en.md).
