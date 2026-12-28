#pragma once

#include <wx/string.h>
#include <nlohmann/json.hpp>

// Numero em decimal, para as contas da nota: 0,1 e 0,1 mesmo, e a metade arredonda sempre para cima,
// o que um double nao garante. Guarda ate 18 algarismos; em uma conta que passe disso, perde as
// ultimas casas, e nao as primeiras.
class Decimal
{
public:
    Decimal(void) = default;
    Decimal(long long inteiro) : valor(inteiro) {} // sem explicit, para "100 - reducao"

    // Aceita ponto ou virgula. false se nao for um numero, ou se estiver vazio.
    static bool Ler(wxString texto, Decimal& numero);
    // 0 se estiver vazio, ou se nao for um numero.
    static Decimal DoJson(const nlohmann::ordered_json& valor);

    double Double(void) const;
    nlohmann::ordered_json Json(void) const { return Double(); }

    Decimal operator-(void) const;
    Decimal operator+(const Decimal& outro) const;
    Decimal operator-(const Decimal& outro) const { return *this + -outro; }
    Decimal operator*(const Decimal& outro) const;
    Decimal operator/(const Decimal& outro) const; // lanca ERPException se for por zero
    Decimal& operator+=(const Decimal& outro) { return *this = *this + outro; }

    // Com ponto, e zeros ate completar estas casas: "10.50".
    wxString Texto(int casas_minimas) const;

    // Com estas casas, e a metade para longe do zero.
    Decimal Arredondar(int casas) const;

    // -1, 0 ou 1.
    int Sinal(void) const { return (valor > 0) - (valor < 0); }
    bool operator==(const Decimal& outro) const { return (*this - outro).valor == 0; }
    bool operator!=(const Decimal& outro) const { return !(*this == outro); }
    bool operator<(const Decimal& outro) const { return (*this - outro).valor < 0; }
    bool operator>(const Decimal& outro) const { return outro < *this; }

private:
    long long valor = 0; // vezes 10 elevado a -casas
    int casas = 0;

    void TirarZeros(void);
    void TirarCasa(void); // a ultima, arredondando
};
