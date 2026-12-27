// La cola del CSV (datalog.h): qué pasa con la fila que el disco no acepta, aceptó a medias o aceptó sin confirmarlo.
#include <algorithm>
#include <filesystem>
#include <string>

#include "datalog.h"
#include "harness.h"

using namespace cp;

namespace {
struct DiscoRoto : CsvWriter {
  using CsvWriter::CsvWriter;
  long corte{-1};  // cuántos bytes entran de cada intento antes de fallar; -1 = disco sano
  int intentos{0};
  bool put_(std::FILE *file, const std::string &data) override {
    this->intentos++;
    if (this->corte < 0) return CsvWriter::put_(file, data);
    const size_t n = std::min(data.size(), static_cast<size_t>(this->corte));
    std::fwrite(data.data(), 1, n, file);
    return false;
  }
};

struct Carpeta {
  std::string dir;
  Carpeta() {
    static unsigned n = 0;
    this->dir = ".build/csv-writer-" + std::to_string(++n);
    std::filesystem::remove_all(this->dir);
    std::filesystem::create_directories(this->dir);
  }
  ~Carpeta() { std::filesystem::remove_all(this->dir); }
  std::string dia(int32_t day = 0) const { return daily_file_name(day, this->dir); }
};

std::string fila(const std::string &value) {
  LogRecord r;
  r.time_valid = true;
  r.kind = LogKind::EVENT;
  r.id = "prueba";
  r.value = value;
  r.cause = "con \"comillas\", coma y\nsalto";
  return csv_line(r, "Sala");
}

std::string valores(const std::string &path) {
  std::string out;
  stream_csv_file(path, [&](const std::string &line) {
    LogRecord r;
    if (read_csv_record(line, 0, r)) out += r.value + " ";
  });
  return out;
}

constexpr CsvWriter::Limits kSinEspera{1 << 20, 0, 1000};
}  // namespace

TEST_CASE("cola del CSV: una fila escrita a medias queda entera, una sola vez") {
  const size_t largo = fila("b").size() + 1;
  // Cada punto de corte: nada, a mitad de las comillas, sin el salto final, entera sin confirmar.
  for (size_t corte = 0; corte <= largo; corte++) {
    Carpeta c;
    DiscoRoto w(kSinEspera);
    w.write(c.dia(), fila("a"), 0);
    w.corte = static_cast<long>(corte);
    w.write(c.dia(), fila("b"), 0);
    CHECK_EQ(w.pending(), 1U);
    w.write(c.dia(), fila("c"), 0);  // el reintento también falla, a medias
    w.corte = -1;
    w.write(c.dia(), fila("d"), 0);
    CHECK_EQ(w.pending(), 0U);
    CHECK_EQ(w.lost(), 0U);
    CHECK_EQ(valores(c.dia()), std::string("a b c d "));
  }
}

TEST_CASE("cola del CSV: la primera fila del archivo, cortada en cualquier punto, tampoco se repite") {
  const size_t largo = std::string(kCsvHeader).size() + 1 + fila("a").size() + 1;
  for (size_t corte = 0; corte <= largo; corte++) {
    Carpeta c;
    DiscoRoto w(kSinEspera);
    w.corte = static_cast<long>(corte);
    w.write(c.dia(), fila("a"), 0);
    w.corte = -1;
    w.write(c.dia(), fila("b"), 0);
    CHECK_EQ(w.pending(), 0U);
    CHECK_EQ(valores(c.dia()), std::string("a b "));
  }
}

TEST_CASE("cola del CSV: con el tope lleno se pierde la fila más vieja y se cuenta") {
  Carpeta c;
  const size_t cada = fila("0").size() + sizeof(std::string);
  DiscoRoto w(CsvWriter::Limits{3 * cada, 0, 1000});
  std::filesystem::create_directories(c.dia(0));  // con una carpeta en su lugar, el archivo no se deja abrir
  std::filesystem::create_directories(c.dia(1));
  w.write(c.dia(0), fila("0"), 0);
  w.write(c.dia(0), fila("1"), 0);
  w.write(c.dia(1), fila("2"), 0);
  CHECK_EQ(w.lost(), 0U);
  w.write(c.dia(1), fila("3"), 0);
  w.write(c.dia(1), fila("4"), 0);  // no queda nada del primer día
  CHECK_EQ(w.pending(), 3U);
  CHECK_EQ(w.lost(), 2U);
  w.write(c.dia(1), fila("5"), 0);  // dentro del mismo día también se va la más vieja, la 2
  CHECK_EQ(w.pending(), 3U);
  CHECK_EQ(w.lost(), 3U);
  w.write(c.dia(1), fila(std::string(4 * cada, 'x')), 0);  // no entra sola: no desaloja a las demás
  CHECK_EQ(w.pending(), 3U);
  CHECK_EQ(w.lost(), 4U);
  std::filesystem::remove_all(c.dia(0));
  std::filesystem::remove_all(c.dia(1));
  w.write(c.dia(1), fila("6"), 0);
  CHECK_EQ(w.pending(), 0U);
  CHECK_EQ(valores(c.dia(1)), std::string("3 4 5 6 "));
  CHECK_EQ(valores(c.dia(0)), std::string(""));
}

TEST_CASE("cola del CSV: con el tope lleno la fila cortada en el archivo se completa, no se pierde") {
  Carpeta c;
  const size_t cada = fila("0").size() + sizeof(std::string);
  DiscoRoto w(CsvWriter::Limits{2 * cada, 0, 1000});
  w.write(c.dia(), fila("0"), 0);
  w.corte = 7;
  for (const char *v : {"1", "2", "3"}) w.write(c.dia(), fila(v), 0);
  CHECK_EQ(w.pending(), 2U);
  CHECK_EQ(w.lost(), 1U);
  w.corte = -1;
  w.write(c.dia(), fila("4"), 0);
  CHECK_EQ(valores(c.dia()), std::string("0 1 3 4 "));
}

TEST_CASE("cola del CSV: si el archivo cambió mientras fallaba, la fila va entera al que está") {
  Carpeta c;
  DiscoRoto w(kSinEspera);
  w.write(c.dia(), fila("a"), 0);
  w.corte = 7;
  w.write(c.dia(), fila("b"), 0);
  std::filesystem::remove_all(c.dia());  // otra tarjeta, vacía
  w.corte = -1;
  w.write(c.dia(), fila("c"), 0);
  CHECK_EQ(valores(c.dia()), std::string("b c "));
  std::string primera;
  stream_csv_file(c.dia(), [&](const std::string &line) { if (primera.empty()) primera = line; });
  CHECK_EQ(primera.find(kCsvHeader), size_t{0});
}

TEST_CASE("cola del CSV: en el loop espera entre intentos y lo atrasado entra de a pocas filas") {
  Carpeta c;
  DiscoRoto w(CsvWriter::Limits{1 << 20, 30000, 4});
  w.corte = 0;
  std::string todas;
  for (uint32_t i = 0; i < 10; i++) {
    w.write(c.dia(), fila(std::to_string(i)), 1000 + i * 1000);
    todas += std::to_string(i) + " ";
  }
  CHECK_EQ(w.intentos, 1);
  w.corte = -1;
  w.retry(30999);
  CHECK_EQ(w.intentos, 1);
  w.retry(31000);
  CHECK_EQ(w.pending(), 6U);
  w.write(c.dia(), fila("10"), 31000);  // la nueva espera su turno detrás de las atrasadas
  CHECK_EQ(w.pending(), 3U);
  w.write(c.dia(), fila("11"), 31000);
  CHECK_EQ(w.pending(), 0U);
  CHECK_EQ(valores(c.dia()), todas + "10 11 ");
}
