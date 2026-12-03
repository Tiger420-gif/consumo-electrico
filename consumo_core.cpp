// Nucleo de calculo C++ - Examen 3 (IE313 / EE463)
// Uso:  consumo_core <archivo_entrada.txt>
// Salida: JSON por stdout. Codigo de salida 0 = ok, 2 = entrada invalida.
//
// Formato de entrada (texto, separador coma, indices desde cero implicitos):
//   DT,<horas>            Delta t por intervalo, finito y > 0
//   TARIFA,<COP/kWh>      finita y >= 0
//   FILAS,<m>             entero >= 1
//   COLUMNAS,<n>          entero >= 1
//   <m lineas con n potencias en W, finitas y >= 0>
//
// Modelo:  E_j = dt/1000 * sum_i P_ij ;  E = sum_j E_j ;  C = c*E ;  Ptot_i = sum_j P_ij

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using Matriz = std::vector<std::vector<double>>;

struct Entrada {
    double dt = 0.0;
    double tarifa = 0.0;
    std::size_t filas = 0;
    std::size_t columnas = 0;
    Matriz P;
};

struct Resultado {
    std::vector<double> energia_equipo;      // kWh
    double energia_total = 0.0;              // kWh
    double costo = 0.0;                      // COP
    std::vector<double> potencia_intervalo;  // W
};

static std::string recortar(const std::string& s) {
    const char* esp = " \t\r\n";
    std::size_t a = s.find_first_not_of(esp);
    if (a == std::string::npos) return "";
    std::size_t b = s.find_last_not_of(esp);
    return s.substr(a, b - a + 1);
}

static std::vector<std::string> separar(const std::string& linea) {
    std::vector<std::string> out;
    std::string tok;
    std::stringstream ss(linea);
    while (std::getline(ss, tok, ',')) out.push_back(recortar(tok));
    if (!linea.empty() && linea.back() == ',') out.push_back("");
    return out;
}

// Convierte el texto completo a double; rechaza vacio, basura, NaN e infinito.
static double a_double(const std::string& t, const std::string& donde) {
    if (t.empty()) throw std::runtime_error("valor vacio en " + donde);
    char* fin = nullptr;
    errno = 0;
    double v = std::strtod(t.c_str(), &fin);
    if (fin == t.c_str() || *fin != '\0')
        throw std::runtime_error("valor no numerico '" + t + "' en " + donde);
    if (errno == ERANGE || !std::isfinite(v))
        throw std::runtime_error("valor no finito en " + donde);
    return v;
}

static std::size_t a_entero_positivo(const std::string& t, const std::string& donde) {
    double v = a_double(t, donde);
    if (v < 1.0 || v != std::floor(v))
        throw std::runtime_error(donde + " debe ser un entero >= 1");
    return static_cast<std::size_t>(v);
}

static std::string leer_clave(std::istream& in, const std::string& clave) {
    std::string linea;
    while (std::getline(in, linea)) {
        linea = recortar(linea);
        if (linea.empty()) continue;
        auto partes = separar(linea);
        if (partes.size() != 2 || partes[0] != clave)
            throw std::runtime_error("se esperaba la linea '" + clave + ",<valor>'");
        return partes[1];
    }
    throw std::runtime_error("entrada vacia o incompleta: falta " + clave);
}

Entrada leer_entrada(const std::string& ruta) {
    std::ifstream in(ruta);
    if (!in) throw std::runtime_error("no se pudo abrir el archivo de entrada");
    Entrada e;
    e.dt = a_double(leer_clave(in, "DT"), "DT");
    e.tarifa = a_double(leer_clave(in, "TARIFA"), "TARIFA");
    e.filas = a_entero_positivo(leer_clave(in, "FILAS"), "FILAS");
    e.columnas = a_entero_positivo(leer_clave(in, "COLUMNAS"), "COLUMNAS");
    if (e.dt <= 0.0) throw std::runtime_error("DT debe ser > 0");
    if (e.tarifa < 0.0) throw std::runtime_error("TARIFA debe ser >= 0");

    std::string linea;
    while (std::getline(in, linea)) {
        linea = recortar(linea);
        if (linea.empty()) continue;
        if (e.P.size() >= e.filas)
            throw std::runtime_error("hay mas filas de datos que las declaradas");
        auto toks = separar(linea);
        if (toks.size() != e.columnas)
            throw std::runtime_error("tabla no rectangular: la fila " +
                std::to_string(e.P.size()) + " tiene " + std::to_string(toks.size()) +
                " valores y se esperaban " + std::to_string(e.columnas));
        std::vector<double> fila;
        for (std::size_t j = 0; j < toks.size(); ++j) {
            double v = a_double(toks[j], "fila " + std::to_string(e.P.size()) +
                                         ", columna " + std::to_string(j));
            if (v < 0.0)
                throw std::runtime_error("potencia negativa en fila " +
                    std::to_string(e.P.size()) + ", columna " + std::to_string(j));
            fila.push_back(v);
        }
        e.P.push_back(fila);
    }
    if (e.P.size() != e.filas)
        throw std::runtime_error("hay menos filas de datos que las declaradas");
    return e;
}

Resultado calcular(const Entrada& e) {
    Resultado r;
    r.energia_equipo.assign(e.columnas, 0.0);
    r.potencia_intervalo.assign(e.filas, 0.0);
    for (std::size_t i = 0; i < e.filas; ++i)
        for (std::size_t j = 0; j < e.columnas; ++j) {
            r.energia_equipo[j] += e.P[i][j];
            r.potencia_intervalo[i] += e.P[i][j];
        }
    for (double& x : r.energia_equipo) {
        x *= e.dt / 1000.0;
        r.energia_total += x;
    }
    r.costo = e.tarifa * r.energia_total;
    if (!std::isfinite(r.energia_total) || !std::isfinite(r.costo))
        throw std::runtime_error("el resultado no es finito (desbordamiento)");
    return r;
}

static std::string num(double v) {
    char buf[40];
    std::snprintf(buf, sizeof buf, "%.12g", v);
    return buf;
}

static std::string lista(const std::vector<double>& v) {
    std::string s = "[";
    for (std::size_t i = 0; i < v.size(); ++i) s += (i ? "," : "") + num(v[i]);
    return s + "]";
}

static std::string escapar(const std::string& s) {
    std::string o;
    for (char c : s) {
        if (c == '"' || c == '\\') o += '\\';
        if (c == '\n') { o += ' '; continue; }
        o += c;
    }
    return o;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cout << "{\"ok\":false,\"error\":\"uso: consumo_core <archivo_entrada>\"}\n";
        return 2;
    }
    try {
        Entrada e = leer_entrada(argv[1]);
        Resultado r = calcular(e);
        std::cout << "{\"ok\":true,\"nucleo\":\"cpp\",\"filas\":" << e.filas
                  << ",\"columnas\":" << e.columnas
                  << ",\"energia_equipo_kwh\":" << lista(r.energia_equipo)
                  << ",\"energia_total_kwh\":" << num(r.energia_total)
                  << ",\"costo_cop\":" << num(r.costo)
                  << ",\"potencia_intervalo_w\":" << lista(r.potencia_intervalo)
                  << "}\n";
        return 0;
    } catch (const std::exception& ex) {
        std::cout << "{\"ok\":false,\"error\":\"" << escapar(ex.what()) << "\"}\n";
        return 2;
    }
}
