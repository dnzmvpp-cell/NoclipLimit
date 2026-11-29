#pragma once
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>
#include "rules.hpp"

struct Save {
    std::string nome;
    std::vector<Regra> regras;
};

struct Dados {
    int ativo = 0;
    std::vector<Save> saves;
};

inline std::string escreverRegras(std::vector<Regra> const& regras) {
    std::string s;
    for (auto const& r : regras) {
        s += std::to_string(r.inicio) + ":" + std::to_string(r.mortes) + ",";
    }
    return s;
}

// primeira linha: save ativo. Depois, uma linha por save: nome<TAB>regras
inline std::string escreverDados(Dados const& d) {
    std::string s = std::to_string(d.ativo) + "\n";
    for (auto const& save : d.saves) {
        std::string nome = save.nome;
        for (auto& c : nome) {
            if (c == '\t' || c == '\n') c = ' ';
        }
        s += nome + "\t" + escreverRegras(save.regras) + "\n";
    }
    return s;
}

inline Dados lerDados(std::string const& texto) {
    Dados d;
    std::stringstream ss(texto);
    std::string linha;
    if (std::getline(ss, linha)) d.ativo = std::atoi(linha.c_str());
    while (std::getline(ss, linha)) {
        auto tab = linha.find('\t');
        if (tab == std::string::npos) continue;
        d.saves.push_back({linha.substr(0, tab), lerRegras(linha.substr(tab + 1))});
    }
    if (d.ativo < 0 || d.ativo >= static_cast<int>(d.saves.size())) d.ativo = 0;
    return d;
}
