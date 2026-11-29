#pragma once
#include <algorithm>
#include <sstream>
#include <string>
#include <vector>

struct Regra {
    int inicio;  // porcentagem onde o trecho comeca
    int mortes;  // mortes permitidas no trecho
};

// "0:0, 30:5, 45:2" -> lista ordenada. Entradas invalidas sao ignoradas.
inline std::vector<Regra> lerRegras(std::string const& texto) {
    std::vector<Regra> regras;
    std::stringstream tudo(texto);
    std::string item;
    while (std::getline(tudo, item, ',')) {
        std::stringstream ss(item);
        int inicio = 0, mortes = 0;
        char sep = 0;
        if (ss >> inicio >> sep >> mortes && sep == ':' &&
            inicio >= 0 && inicio <= 100 && mortes >= 0) {
            regras.push_back({inicio, mortes});
        }
    }
    std::stable_sort(regras.begin(), regras.end(),
        [](Regra const& a, Regra const& b) { return a.inicio < b.inicio; });
    return regras;
}

// Trecho que vale na porcentagem atual. Antes da primeira regra: 0 mortes.
inline Regra regraAtual(std::vector<Regra> const& regras, float porcento) {
    Regra atual{0, 0};
    for (auto const& r : regras) {
        if (porcento >= r.inicio) atual = r;
    }
    return atual;
}
