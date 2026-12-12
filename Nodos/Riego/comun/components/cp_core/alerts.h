// Avisos por Telegram: el mismo aviso sale como máximo una vez por intervalo.
// De fábrica: dispositivo sin señal y bomba sin flujo; lo demás llega por la acción "avisar".
#pragma once
#include <cstdint>
#include <functional>
#include <utility>
#include <map>
#include <set>
#include <string>
#include <deque>
#include <vector>
#include "clock.h"

#include "io.h"

namespace cp {

// Por defecto.
constexpr uint32_t kDefaultAlertRepeatMs = 10U * 60U * 1000U;
constexpr uint32_t kDefaultDeviceSilentMs = 5U * 60U * 1000U;

class Alerts {
 public:
  explicit Alerts(Notifier *notifier, uint32_t repeat_ms = kDefaultAlertRepeatMs,
                  uint32_t device_silent_ms = kDefaultDeviceSilentMs)
      : notifier_(notifier), repeat_ms_(repeat_ms), device_silent_ms_(device_silent_ms) {}
  // Ajustes (Avisos): cambia los tiempos en caliente; el próximo aviso ya usa el valor nuevo.
  void set_timing(uint32_t repeat_ms, uint32_t device_silent_ms) {
    this->repeat_ms_ = repeat_ms;
    this->device_silent_ms_ = device_silent_ms;
  }

  // Manda el aviso salvo que el mismo `key` haya salido hace menos del intervalo.
  // Devuelve true si salió. `ref` es la causa, segmentos separados por '\n'
  // (pantalla, objeto, campo). Vacío no borra una causa que el aviso ya tenía. `device` es el equipo al que
  // pertenece el aviso (vacío no borra el que ya tenía). `back` es lo que manda recover cuando se resuelve
  // («Puerta cerrada»); vacío = «Se resolvió: <texto>». Por Telegram sale «⚠️ <texto>», y la repetición de un
  // aviso que sigue activo, «⚠️ Sigue: <texto>».
  bool raise(const std::string &key, const std::string &text, uint32_t now_ms, const std::string &ref = "",
             const std::string &device = "", const std::string &back = "") {
    return this->raise_(key, text, now_ms, ref, device, back, true);
  }
  // Como raise, pero el texto sale tal cual lo escribió quien lo instala (acción «avisar» de una regla): sin ⚠️.
  bool notice(const std::string &key, const std::string &text, uint32_t now_ms, const std::string &ref = "") {
    return this->raise_(key, text, now_ms, ref, "", "", false);
  }
  // false si los avisos no pueden salir (Telegram sin configurar); raise igual los cuenta para no reintentar.
  bool can_send() const;
  struct Event {
    std::string key;
    std::string text;
    uint32_t at_ms;
    int64_t epoch_s;
    bool active;
    // Causa estructurada (segmentos con '\n'). No es un rótulo y no se usa para indexar.
    std::string ref;
    // Equipo al que pertenece el aviso (vacío si no hay uno).
    std::string device;
    // Texto de la vuelta (ver raise).
    std::string back;
  };
  void set_time(const WallTime &wall) { wall_ = wall; }
  void clear(const std::string &key, uint32_t now_ms);
  // Cierra un aviso porque el equipo o sensor volvió: si el aviso ya salió por Telegram, manda «✅ <back>».
  // `back`, si no está vacío, reemplaza el que se guardó en raise (para decir cuánto duró, por ejemplo).
  void recover(const std::string &key, uint32_t now_ms, const std::string &back = "");
  // Descarta de la lista la ocurrencia activa `key` cuyo at_ms es `at_ms`. No frena el reenvío por Telegram ni
  // toca el historial. false si esa ocurrencia ya no está activa (se cerró y volvió: es otra).
  bool dismiss(const std::string &key, uint32_t at_ms);
  bool is_dismissed(const std::string &key) const { return this->dismissed_.count(key) != 0; }
  const std::map<std::string, Event> &active() const { return active_; }
  const std::deque<Event> &history() const { return history_; }
  // Historial que sobrevive al reinicio: `older` (de viejo a nuevo) se antepone a lo ya anotado, sin tocar lo activo,
  // el reenvío ni Telegram. `note` suma un evento informativo (no es un aviso) al final. Tope: el del historial.
  void restore_history(const std::vector<Event> &older);
  // Se invoca al registrar un evento nuevo; restaurar no dispara escrituras ni notificaciones.
  void on_history_changed(std::function<void()> callback) { history_changed_ = std::move(callback); }
  void note(const std::string &key, const std::string &text, int64_t epoch_s) {
    this->record_(Event{key, text, 0, epoch_s, false, "", "", ""});
  }

  // Dispositivos: se anota cada vez que se oye uno; check_devices avisa por los callados.
  void device_seen(const std::string &device, uint32_t now_ms);
  void device_offline(const std::string &device, uint32_t now_ms);
  // Configurado pero todavía no oído: inicia vigilancia sin inventar una observación.
  void watch_device(const std::string &device, uint32_t now_ms);
  // Deja de vigilar un dispositivo (eliminado, o con otro id en el alta).
  void forget_device(const std::string &device);
  void check_devices(uint32_t now_ms);
  // Presentación actual por id/clave exactos. Nunca se usa para indexar avisos ni fuentes.
  void set_names(const std::map<std::string, std::string> &devices, const std::map<std::string, std::string> &links = {}) {
    this->names_.clear();
    for (const auto &entry : devices) this->names_["device:" + entry.first] = entry.second;
    for (const auto &entry : links) this->names_["link:" + entry.first] = entry.second;
  }
  std::string display_device_name(const std::string &id) const { return this->name_("device:", id); }
  std::string display_name(const std::string &key) const {
    return this->name_("link:", key);
  }
  bool device_silent(const std::string &device, uint32_t now_ms) const;
  // Pausa de avisos (no cambia device_silent: el control sigue viendo el equipo como callado).
  // until_epoch: -1 hasta reactivar, >0 epoch UTC de fin, 0 quita la pausa.
  void set_pause(const std::string &device, int64_t until_epoch);
  // Pausa vigente: la de Equipos o una actualización de firmware en curso (hold).
  bool paused(const std::string &device) const { return this->paused_by_user(device) || this->held_.count(device) != 0; }
  // La de Equipos: -1 siempre; por hora, sólo con hora real y antes del fin (sin hora, avisa).
  bool paused_by_user(const std::string &device) const;
  // Mientras se actualiza el firmware de un equipo (el nodo se reinicia), sus avisos callan como en pausa, por millis y
  // sin guardarse. for_ms 0 la levanta; sweep la levanta sola al vencer.
  void hold(const std::string &device, uint32_t now_ms, uint32_t for_ms);

  // Olvida lo que ya pasó el intervalo, así la vuelta de millis no silencia un aviso.
  void sweep(uint32_t now_ms);

 private:
  std::string name_(const char *prefix, const std::string &key) const {
    const auto it = this->names_.find(std::string(prefix) + key);
    return it == this->names_.end() || it->second.empty() ? key : it->second;
  }
  struct Sent {
    uint32_t at_ms;
  };
  struct Seen {
    uint32_t at_ms;
    bool silent;
  };
  std::function<void()> history_changed_;
  Notifier *notifier_;
  // Con 0 (una sola vez), lo que se abre y se cierra enseguida (una regla que avisa, un equipo que rebota) igual
  // espera la ventana de fábrica para volver a salir.
  uint32_t resend_window_ms_() const { return this->repeat_ms_ != 0 ? this->repeat_ms_ : kDefaultAlertRepeatMs; }
  uint32_t repeat_ms_;
  uint32_t device_silent_ms_;
  std::map<std::string, Sent> sent_;
  std::map<std::string, Seen> devices_;
  std::map<std::string, std::string> names_;
  // Pausa de avisos por equipo: epoch UTC de fin, o -1 hasta reactivar. Copia de Device::watch_pause_until.
  std::map<std::string, int64_t> paused_;
  struct Hold {
    uint32_t at_ms;
    uint32_t for_ms;
  };
  std::map<std::string, Hold> held_;
  WallTime wall_;
  std::map<std::string, Event> active_;
  // Claves activas cuyo aviso salió por Telegram (para decidir si la vuelta manda «Volvió»).
  std::set<std::string> announced_;
  // Claves activas descartadas en la lista. Se borran al cerrar: una vuelta es otra ocurrencia.
  std::set<std::string> dismissed_;
  std::deque<Event> history_;
  void record_(const Event &event);
  bool raise_(const std::string &key, const std::string &text, uint32_t now_ms, const std::string &ref,
              const std::string &device, const std::string &back, bool marked);
};

}  // namespace cp
