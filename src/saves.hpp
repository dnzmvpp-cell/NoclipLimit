#pragma once
#include <cstdlib>
#include <sstream>
#include <string>
#include <vector>
#include "rules.hpp"

struct Save {
    std::string nome;
    std::vector<Regra> regras;    // limite de mortes
    std::vector<Regra> accuracy;  // accuracy minima (campo "mortes" = %)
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

// primeira linha: save ativo. Depois: nome<TAB>mortes<TAB>accuracy
inline std::string escreverDados(Dados const& d) {
    std::string s = std::to_string(d.ativo) + "\n";
    for (auto const& save : d.saves) {
        std::string nome = save.nome;
        for (auto& c : nome) {
            if (c == '\t' || c == '\n') c = ' ';
        }
        s += nome + "\t" + escreverRegras(save.regras) + "\t" + escreverRegras(save.accuracy) + "\n";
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
        auto tab2 = linha.find('\t', tab + 1);
        Save save{linha.substr(0, tab), {}, {}};
        if (tab2 == std::string::npos) {
            save.regras = lerRegras(linha.substr(tab + 1));  // formato antigo
        } else {
            save.regras = lerRegras(linha.substr(tab + 1, tab2 - tab - 1));
            save.accuracy = lerRegras(linha.substr(tab2 + 1));
        }
        d.saves.push_back(save);
    }
    if (d.ativo < 0 || d.ativo >= static_cast<int>(d.saves.size())) d.ativo = 0;
    return d;
}

// limite que vale na porcentagem atual. Lista vazia: -1 (sem limite).
// antesDaPrimeira: valor usado antes do primeiro trecho.
inline int limiteEm(std::vector<Regra> const& regras, float porcento, int antesDaPrimeira) {
    if (regras.empty()) return -1;
    int limite = antesDaPrimeira;
    for (auto const& r : regras) {
        if (porcento >= r.inicio) limite = r.mortes;
    }
    return limite;
}

inline float calcularAccuracy(int batendo, int total) {
    if (total <= 0) return 100.f;
    return 100.f * (1.f - static_cast<float>(batendo) / total);
}
