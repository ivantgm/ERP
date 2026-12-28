#include "Decimal.h"
#include "ClassException.h"
#include "Util.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

static const long long MAXIMO = 999999999999999999; // 18 algarismos

static bool Cabe(long long a, long long b) // a vezes b
{
    return a == 0 || b == 0 || std::llabs(a) <= MAXIMO / std::llabs(b);
}

bool Decimal::Ler(wxString texto, Decimal& numero)
{
    texto.Trim().Trim(false).Replace(",", ".");
    if (texto.find_first_of("eE") != wxString::npos) { // o JSON escreve assim os muito pequenos
        double valor = 0;
        if (!texto.ToCDouble(&valor)) {
            return false;
        }
        texto = wxString::FromCDouble(valor, 12);
    }
    Decimal lido;
    bool negativo = false, ponto = false, algum = false;
    for (size_t i = 0; i < texto.length(); i++) {
        const wxUniChar letra = texto[i];
        if (i == 0 && (letra == '-' || letra == '+')) {
            negativo = letra == '-';
        }
        else if (letra == '.' && !ponto) {
            ponto = true;
        }
        else if (letra >= '0' && letra <= '9') {
            algum = true;
            if (lido.valor > MAXIMO / 10) {
                if (!ponto) {
                    return false; // grande demais
                }
                continue; // casas que nao cabem
            }
            lido.valor = lido.valor * 10 + static_cast<int>(letra.GetValue() - '0');
            lido.casas += ponto;
        }
        else {
            return false;
        }
    }
    if (!algum) {
        return false;
    }
    lido.TirarZeros();
    numero = negativo ? -lido : lido;
    return true;
}

Decimal Decimal::DoJson(const nlohmann::ordered_json& valor)
{
    Decimal numero;
    return Ler(TextoDoJson(valor), numero) ? numero : Decimal();
}

double Decimal::Double(void) const
{
    return static_cast<double>(valor) / std::pow(10.0, casas); // a divisao de dois exatos da o double mais perto
}

void Decimal::TirarZeros(void)
{
    while (casas > 0 && valor % 10 == 0) {
        valor /= 10;
        casas--;
    }
}

void Decimal::TirarCasa(void)
{
    const int resto = static_cast<int>(valor % 10);
    valor = valor / 10 + (resto >= 5) - (resto <= -5);
    casas--;
}

wxString Decimal::Texto(int casas_minimas) const
{
    wxString digitos = wxString::Format("%lld", std::llabs(valor));
    wxString fracao;
    if (casas > 0) {
        digitos.Pad(std::max(0, casas + 1 - static_cast<int>(digitos.length())), '0', false);
        fracao = digitos.Right(casas);
        digitos.RemoveLast(casas);
    }
    fracao.Pad(std::max(0, casas_minimas - static_cast<int>(fracao.length())), '0');
    return (valor < 0 ? "-" : "") + digitos + (fracao.empty() ? wxString() : "." + fracao);
}

Decimal Decimal::operator-(void) const
{
    Decimal oposto = *this;
    oposto.valor = -valor;
    return oposto;
}

Decimal Decimal::operator+(const Decimal& outro) const
{
    Decimal a = *this, b = outro;
    while (a.casas != b.casas) {
        Decimal& menor = a.casas < b.casas ? a : b;
        Decimal& maior = a.casas < b.casas ? b : a;
        if (Cabe(menor.valor, 10)) {
            menor.valor *= 10;
            menor.casas++;
        }
        else {
            maior.TirarCasa();
        }
    }
    a.valor += b.valor; // com 18 algarismos cada um, a soma ainda cabe
    if (std::llabs(a.valor) > MAXIMO && a.casas > 0) {
        a.TirarCasa();
    }
    a.TirarZeros();
    return a;
}

Decimal Decimal::operator*(const Decimal& outro) const
{
    Decimal a = *this, b = outro;
    while (!Cabe(a.valor, b.valor)) {
        Decimal& maior = std::llabs(a.valor) > std::llabs(b.valor) ? a : b;
        Decimal& menor = &maior == &a ? b : a;
        if (maior.casas > 0) {
            maior.TirarCasa();
        }
        else if (menor.casas > 0) {
            menor.TirarCasa();
        }
        else {
            throw ERPException(L"O valor é grande demais para a conta.");
        }
    }
    a.valor *= b.valor;
    a.casas += b.casas;
    a.TirarZeros();
    return a;
}

Decimal Decimal::operator/(const Decimal& outro) const
{
    if (outro.valor == 0) {
        throw ERPException(L"Divisão por zero.");
    }
    Decimal divisor = outro;
    while (std::llabs(divisor.valor) > MAXIMO / 10) { // o resto vezes 10 precisa caber
        divisor.TirarCasa();
    }
    Decimal resultado;
    resultado.valor = valor / divisor.valor;
    resultado.casas = casas - divisor.casas;
    long long resto = valor % divisor.valor;
    while (resultado.casas < 0 || (resto != 0 && Cabe(resultado.valor, 100))) {
        if (!Cabe(resultado.valor, 10)) {
            throw ERPException(L"O valor é grande demais para a conta.");
        }
        resto *= 10;
        resultado.valor = resultado.valor * 10 + resto / divisor.valor;
        resultado.casas++;
        resto %= divisor.valor;
    }
    resultado.TirarZeros();
    return resultado;
}

Decimal Decimal::Arredondar(int casas) const
{
    Decimal arredondado = *this;
    if (this->casas > casas) {
        while (arredondado.casas > casas + 1) { // so corta, para nao arredondar duas vezes
            arredondado.valor /= 10;
            arredondado.casas--;
        }
        arredondado.TirarCasa();
        arredondado.TirarZeros();
    }
    return arredondado;
}
