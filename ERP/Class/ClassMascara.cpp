#include "ClassMascara.h"
#include "ClassException.h"
#include <wx/crt.h>
#include <algorithm>
#include <string>

static bool Sinal(wxUniChar c)
{
    return c != '9' && c != 'A' && c != '*';
}

static bool Numero(wxUniChar c)
{
    return c >= '0' && c <= '9';
}

// Sem acento: so as letras que um CNPJ pode ter.
static bool LetraOuNumero(wxUniChar c)
{
    return Numero(c) || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

// Encaixa o texto na mascara. O que nao couber e descartado, e os sinais so
// entram quando ha algo depois deles, para o Backspace funcionar.
static wxString Aplicar(const wxString& texto, const wxString& mascara)
{
    wxString resultado, sinais;
    size_t i = 0;
    for (const wxUniChar c : texto) {
        bool usado = false;
        while (!usado && i < mascara.length() && Sinal(mascara[i])) {
            sinais += mascara[i];
            usado = c == mascara[i];
            i++;
        }
        if (usado || i >= mascara.length()) {
            continue;
        }
        const wxUniChar tipo = mascara[i];
        if (tipo == '*' || (tipo == '9' && Numero(c)) || (tipo == 'A' && wxIsalpha(c))) {
            resultado += sinais + c;
            sinais.clear();
            i++;
        }
    }
    // Sinais do fim, como em "(99)", completam o texto.
    if (!resultado.empty() && i == mascara.length()) {
        resultado += sinais;
    }
    return resultado;
}

static bool Completa(const wxString& texto, const wxString& mascara)
{
    return texto.length() == mascara.length() && Aplicar(texto, mascara) == texto;
}

// Os dois ultimos numeros conferem os anteriores (modulo 11). Uma letra vale o codigo
// ASCII dela menos 48, como a Receita definiu para o CNPJ; os numeros valem eles mesmos.
static const wchar_t* CPF_CNPJ_INVALIDO = L"CPF/CNPJ inválido";

static bool DigitosConferem(const std::string& texto, int maior_peso)
{
    for (size_t digito = texto.size() - 2; digito < texto.size(); digito++) {
        int soma = 0, peso = 2;
        for (size_t i = digito; i-- > 0;) {
            soma += (texto[i] - '0') * peso;
            peso = peso == maior_peso ? 2 : peso + 1;
        }
        const int resto = soma % 11;
        if (texto[digito] - '0' != (resto < 2 ? 0 : 11 - resto)) {
            return false;
        }
    }
    return true;
}

ClassMascara::ClassMascara(const Json& no)
{
    if (!no.is_object()) {
        return;
    }
    const std::string tipo = no.value("tipo", "");
    gravada = no.value("gravar_mascara", false);
    if (tipo == "cpf-cnpj") {
        cpf_cnpj = true;
        mascaras = { "***.***.***-**", "**.***.***/****-**" };
    }
    else if (tipo == "texto" || tipo.empty()) {
        for (const std::string& mascara : no.value("mascaras", std::vector<std::string>())) {
            mascaras.push_back(wxString::FromUTF8(mascara));
        }
        const wxString mascara = wxString::FromUTF8(no.value("mascara", ""));
        if (mascaras.empty() && !mascara.empty()) {
            unica = true;
            mascaras.push_back(mascara);
        }
    }
}

wxString ClassMascara::Digitar(const wxString& texto) const
{
    return unica ? Aplicar(texto, mascaras[0]) : cpf_cnpj ? texto.Upper() : texto;
}

wxString ClassMascara::Mostrar(const wxString& texto) const
{
    if (!Existe()) {
        return texto;
    }
    const wxString limpo = Retirar(texto);
    for (const wxString& mascara : mascaras) {
        const size_t fim = mascara.find_last_of("9A*"); // sinais do fim, como em "(99)"
        const wxString encaixado = Aplicar(limpo, mascara.Left(fim + 1)) + mascara.Mid(fim + 1);
        const size_t espacos = std::count_if(mascara.begin(), mascara.end(), [](wxUniChar c) { return !Sinal(c); });
        if (espacos == limpo.length() && Completa(encaixado, mascara)) {
            return encaixado;
        }
    }
    return unica ? texto : limpo;
}

wxString ClassMascara::Retirar(const wxString& texto) const
{
    if (!Existe()) {
        return texto;
    }
    wxString limpo;
    for (const wxString& mascara : mascaras) {
        if (!cpf_cnpj && Completa(texto, mascara)) {
            for (size_t i = 0; i < texto.length(); i++) {
                if (!Sinal(mascara[i])) {
                    limpo += texto[i];
                }
            }
            return limpo;
        }
    }
    // Incompleto, ou de outro formato: ficam as letras, os numeros e sinais que nenhuma
    // mascara tem, como o + de um telefone de outro pais.
    for (const wxUniChar c : cpf_cnpj ? texto.Upper() : texto) {
        const auto na_mascara = [c](const wxString& mascara) { return mascara.Contains(wxString(c)); };
        const bool sai = cpf_cnpj ? !LetraOuNumero(c) : !wxIsalnum(c) &&
            (wxString(" .-/()").Contains(wxString(c)) || std::any_of(mascaras.begin(), mascaras.end(), na_mascara));
        if (!sai) {
            limpo += c;
        }
    }
    return limpo;
}

wxString ClassMascara::ParaBanco(const wxString& texto) const
{
    return gravada ? Mostrar(texto) : Retirar(texto);
}

void ClassMascara::Conferir(const wxString& texto, const wxString& campo) const
{
    if (texto.empty() || !Existe()) {
        return;
    }
    if (unica && !Completa(texto, mascaras[0])) {
        throw ERPException(wxString::Format(L"O campo \"%s\" precisa estar no formato %s.", campo, mascaras[0]));
    }
    if (!cpf_cnpj) {
        return;
    }
    const std::string limpo = Retirar(texto).utf8_string();
    const bool cpf = limpo.size() == 11;
    if (!cpf && limpo.size() != 14) {
        throw ERPException(CPF_CNPJ_INVALIDO);
    }
    const bool so_numeros = std::all_of(limpo.begin(), limpo.end(), [](char c) { return c >= '0' && c <= '9'; });
    if (so_numeros && limpo.find_first_not_of(limpo[0]) == std::string::npos) {
        return; // 000.000.000-00 e os outros de numeros iguais sao aceitos
    }
    // Nao ha regra da Receita para um CPF com letras: nesse caso, nao ha o que conferir.
    const bool conferir = !cpf || so_numeros;
    const bool fim_em_numeros = Numero(limpo[limpo.size() - 2]) && Numero(limpo.back());
    if (conferir && (!fim_em_numeros || !DigitosConferem(limpo, cpf ? 11 : 9))) {
        throw ERPException(CPF_CNPJ_INVALIDO);
    }
}
