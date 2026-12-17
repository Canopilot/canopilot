**Español** · [English](entrar-desde-afuera.en.md)

# Entrar desde afuera de casa

La web del master anda en la red de tu casa. Para abrirla desde el celular con datos móviles o desde otra casa, hace
falta un camino de afuera hacia adentro. Canopilot usa **Tailscale**: una red privada entre tus equipos, gratis para
uso personal. No abre puertos en el router y anda aunque tu proveedor de internet no te dé IP pública (CGNAT).

![El celular y el master, con Tailscale y la misma cuenta, se ven por una red privada sin abrir puertos del router; el master ESP32-S3 sólo anda desde casa](img/tailscale.svg)

| Master | Desde afuera |
|---|---|
| PC con Windows | sí, con Tailscale en la PC |
| Linux (Raspberry Pi) | sí, con Tailscale en la Pi |
| ESP32-S3 | no: sólo en casa |

El ESP32 no puede correr Tailscale. Si querés entrar desde afuera, el master tiene que ser una PC o una Pi
([Armar el master](armar-el-master.md)).

## 1. En el celular

Instalá la app **Tailscale** (Play Store o App Store) y entrá con una cuenta (Google, Microsoft, Apple o GitHub).
Todos tus equipos tienen que entrar con **la misma cuenta**.

## 2. En el master

### Raspberry Pi o Linux

Al instalar, agregá `--tailscale`:

```
sudo ./instalar.sh --datos /mnt/usb/canopilot --tailscale
```

Aparece un link: abrilo en el celular o en la PC y aceptá con tu cuenta. Si el master ya estaba instalado, correr de
nuevo el instalador con `--tailscale` no toca la config ni los datos.

### PC con Windows

Bajá Tailscale de [tailscale.com/download](https://tailscale.com/download), instalalo y entrá con tu cuenta. El
instalador del master ya deja entrar a la web desde Tailscale (una regla del firewall).

**Que conecte sin que nadie inicie sesión:** clic derecho en el ícono de Tailscale, junto al reloj →
**Preferences → Run unattended**. Sin eso, después de un corte de luz la PC prende y el master anda, pero Tailscale
no conecta hasta que alguien entre a Windows, y desde afuera no abre.

## 3. Abrir la web

Con la app de Tailscale prendida en el celular, abrí:

```
http://<ip-de-tailscale-del-master>:8080/cp/
```

La IP de Tailscale empieza con `100.`. Está en la app, en la lista de equipos, al lado del nombre del master. La web
pide la misma contraseña que en casa.

**Prueba:** apagá la WiFi del celular, quedate con datos móviles y abrí esa dirección: abre Estado.

## 4. La web como app (opcional)

Para instalar la web como app en el celular («Agregar a pantalla de inicio») hace falta https. Tailscale lo da con
`tailscale serve`:

1. en el master, corré `tailscale serve --bg 8080`:
   - en la PC con Windows, en PowerShell (si lo tenías abierto antes de instalar Tailscale, cerralo y abrilo de nuevo);
   - en la Pi, con `sudo` adelante. Si instalaste con `--tailscale`, el instalador ya lo intentó;
2. la primera vez, Tailscale muestra un link para activar Serve en tu red y se queda esperando. Abrilo, aceptá con tu
   cuenta y el comando sigue solo;
3. al terminar muestra la dirección `https://<master>.<tu-red>.ts.net`. Queda andando, también después de reiniciar.

Abrí esa dirección con `/cp/` al final, y desde el menú del navegador, **Agregar a pantalla de inicio** (en el
iPhone, desde Safari: **Compartir › Agregar a inicio**).

**Prueba:** con datos móviles, el ícono de Canopilot abre Estado sin la barra del navegador.

## Lo que hay que saber

- Sólo entran los equipos de tu cuenta de Tailscale. La web sigue pidiendo su contraseña: cambiá la de fábrica
  ([Armar el master › Etapa C](armar-el-master.md#etapa-c--ajustes-y-respaldo)).
- Tailscale vence el acceso de cada equipo a los 180 días. Para el master: en
  [login.tailscale.com/admin/machines](https://login.tailscale.com/admin/machines), en el menú (⋯) del master,
  **Disable key expiry**. En el celular, cuando vence, la app te pide entrar de nuevo con tu cuenta.
- Si el master se apaga o se corta internet en casa, desde afuera no abre. Los nodos siguen igual
  ([Cortes de luz y WiFi](cortes-de-luz-y-wifi.md)).

## Seguí en

- [Armar el master](armar-el-master.md).
- [README del master](../recipes/master/README.md).
- [Todas las guías](README.md).
