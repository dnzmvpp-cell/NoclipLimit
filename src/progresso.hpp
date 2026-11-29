#pragma once
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

// somado entre tentativas de uma mesma fase
struct Acumulado {
    double tempo = 0;
    int mortes = 0;
    int tentativas = 0;
};

struct Progresso {
    std::string nome;
    double tempoRun = 0;     // tentativa que chegou a 100%
    double tempoTotal = 0;   // todas as tentativas
    int mortesTotal = 0;
    int mortesRun = 0;
    float accuracy = 100.f;
    int tentativas = 0;
};

inline std::string escreverAcumulado(Acumulado const& a) {
    std::ostringstream s;
    s << a.tempo << ' ' << a.mortes << ' ' << a.tentativas;
    return s.str();
}

inline Acumulado lerAcumulado(std::string const& texto) {
    Acumulado a;
    std::istringstream s(texto);
    if (!(s >> a.tempo >> a.mortes >> a.tentativas)) return {};
    return a;
}

inline std::string escreverProgressos(std::vector<Progresso> const& lista) {
    std::ostringstream s;
    for (auto const& p : lista) {
        std::string nome = p.nome;
        for (auto& c : nome) {
            if (c == '\t' || c == '\n') c = ' ';
        }
        s << nome << '\t' << p.tempoRun << ' ' << p.tempoTotal << ' ' << p.mortesTotal << ' '
          << p.mortesRun << ' ' << p.accuracy << ' ' << p.tentativas << '\n';
    }
    return s.str();
}

inline std::vector<Progresso> lerProgressos(std::string const& texto) {
    std::vector<Progresso> lista;
    std::istringstream tudo(texto);
    std::string linha;
    while (std::getline(tudo, linha)) {
        auto tab = linha.find('\t');
        if (tab == std::string::npos) continue;
        Progresso p;
        p.nome = linha.substr(0, tab);
        std::istringstream s(linha.substr(tab + 1));
        if (s >> p.tempoRun >> p.tempoTotal >> p.mortesTotal >> p.mortesRun >> p.accuracy >> p.tentativas) {
            lista.push_back(p);
        }
    }
    return lista;
}

inline std::string formatarTempo(double segundos) {
    int t = static_cast<int>(segundos);
    char buf[48];
    if (t >= 3600) std::snprintf(buf, sizeof(buf), "%dh %02dm %02ds", t / 3600, t / 60 % 60, t % 60);
    else std::snprintf(buf, sizeof(buf), "%dm %02ds", t / 60, t % 60);
    return buf;
}
