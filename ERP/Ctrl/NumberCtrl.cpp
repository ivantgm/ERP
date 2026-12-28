#include "NumberCtrl.h"
#include "ClassEstrutura.h"
#include "ClassException.h"
#include "Util.h"
#include <wx/regex.h>
#include <algorithm>
#include <numeric>

using Json = JSONCtrl::Json;

// O decimal aparece arredondado para a precisao; o valor guardado nao muda.
wxString NumberCtrl::TextoDoNumero(const Json& valor, const Json& no)
{
    const int casas = TextoDoAtributo(no, "tipo") == "decimal" ?
        std::min(TamanhoDoAtributo(no, "precisao"), +ClassEstrutura::MAXIMO_PRECISAO) : 0;
    const wxString texto = TextoDoJson(valor);
    return !valor.is_number() && casas <= 0 ? texto : FormatarNumero(texto, casas);
}

wxString NumberCtrl::TextoDaSoma(const Json& itens, const std::string& campo, const Json& no)
{
    std::vector<int> ordem(itens.size());
    std::iota(ordem.begin(), ordem.end(), 0);
    const std::vector<wxString> textos = TextosAcumulados(itens, ordem, campo, no);
    return textos.empty() ? TextoDoNumero(Json(0), no) : textos.back();
}

std::vector<wxString> NumberCtrl::TextosAcumulados(const Json& itens, const std::vector<int>& ordem, const std::string& campo,
    const Json& no)
{
    std::vector<wxString> textos;
    double soma = 0;
    size_t casas = 0;
    for (const int item : ordem) {
        TextoNumero numero;
        double valor = 0;
        if (LerTextoNumero(TextoDoJson(Atributo(itens[item], campo.c_str())), numero) && numero.Texto(".").ToCDouble(&valor)) {
            soma += valor;
            casas = std::max(casas, numero.fracao.length());
        }
        // Com as casas dos valores: 0,1 + 0,2 nao pode dar 0,30000000000000004.
        wxString exata = wxString::FromCDouble(soma, static_cast<int>(std::min<size_t>(casas, ClassEstrutura::MAXIMO_PRECISAO)));
        if (exata.find_first_of("123456789") == wxString::npos) {
            exata.Replace("-", ""); // o que sobra de um saldo zerado nao pode aparecer como -0,00
        }
        textos.push_back(FormatarNumero(exata, TextoDoAtributo(no, "tipo") == "decimal" ?
            std::min(TamanhoDoAtributo(no, "precisao"), +ClassEstrutura::MAXIMO_PRECISAO) : 0));
    }
    return textos;
}

NumberCtrl::NumberCtrl(wxWindow* parent, const Campo& campo, const Json& valor)
    : TextCtrl(parent, campo, valor)
{
    SetMinSize(wxSize(GetSizeFromText(wxString('0', DIGITOS)).x, -1));
    Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& event) {
        FormatarDigitado();
        event.Skip();
    });
    Bind(wxEVT_CHAR_HOOK, [this](wxKeyEvent& event) {
        if (event.GetKeyCode() == WXK_RETURN || event.GetKeyCode() == WXK_NUMPAD_ENTER) {
            FormatarDigitado();
        }
        event.Skip(); // o Enter continua valendo para a tela
    });
    Bind(wxEVT_TEXT, [this](wxCommandEvent& event) {
        formatado.clear();
        event.Skip();
    });
}

wxString NumberCtrl::Texto(void) const
{
    return Formatado() ? completo : GetValue();
}

// Depois de formatado, compara os numeros: 10,123456 aparece como 10,12, e quem digitou 10,120
// quis mudar.
bool NumberCtrl::Mudou(void) const
{
    TextoNumero antes;
    return Formatado() ? !LerTextoNumero(TextoDoJson(Gravado()), antes) || antes.Texto(",") != completo : TextCtrl::Mudou();
}

bool NumberCtrl::Formatado(void) const
{
    return !formatado.empty() && GetValue() == formatado;
}

void NumberCtrl::FormatarDigitado(void)
{
    if (!ComTipo() || !IsEditable() || !Mudou() || Vazio() || Formatado()) {
        return;
    }
    try {
        const wxString numero = LerDigitado(GetValue()).Texto(",");
        const wxString texto = TextoDoNumero(Json(numero.utf8_string()), No());
        if (texto != GetValue()) {
            ChangeValue(texto);
            SetInsertionPointEnd();
        }
        completo = numero;
        formatado = texto;
        MostrarCompleto(numero);
    }
    catch (const ERPException&) {
        // Fica como foi digitado: quem avisa e o Gravar.
    }
}

void NumberCtrl::Preencher(const Json& valor)
{
    TextoNumero numero;
    if (!ComTipo() || !LerTextoNumero(TextoDoJson(valor), numero)) {
        TextCtrl::Preencher(valor);
        formatado.clear();
        return;
    }
    ChangeValue(TextoDoNumero(valor, No()));
    completo = numero.Texto(",");
    formatado = GetValue();
    MostrarCompleto(completo);
}

void NumberCtrl::MostrarCompleto(const wxString& numero)
{
    TextoNumero visivel;
    if (LerTextoNumero(GetValue(), visivel) && visivel.Texto(",") != numero) {
        SetToolTip("Valor completo: " + numero);
    }
    else {
        UnsetToolTip();
    }
}

wxString NumberCtrl::TextoDoTamanho(void) const
{
    if (ComTipo() && Mudou() && Formatado()) {
        return completo; // sem as casas que o formato acrescentou
    }
    return !ComTipo() || Mudou() ? TextCtrl::TextoDoTamanho() : TextoDoJson(Gravado()); // sem as casas so de exibicao
}

void NumberCtrl::Formatar(void)
{
    if (ComTipo()) {
        ChangeValue(TextoDoNumero(Gravado(), No()));
        formatado.clear();
        TextoNumero numero;
        if (LerTextoNumero(TextoDoJson(Gravado()), numero)) {
            MostrarCompleto(numero.Texto(","));
        }
        else {
            UnsetToolTip();
        }
    }
    TextCtrl::Formatar();
}

TextoNumero NumberCtrl::LerDigitado(const wxString& digitado) const
{
    wxString texto = digitado.Strip(wxString::both);
    // "1.234,56" e "1.234": pontos que separam os milhares.
    static const wxRegEx milhares("^-?[1-9][0-9]{0,2}(\\.[0-9]{3})+(,[0-9]+)?$");
    if (milhares.Matches(texto) && (texto.Contains(",") || ComTipo())) {
        ConferirMilhares(texto);
        texto.Replace(".", "");
    }

    TextoNumero numero;
    if (!LerTextoNumero(texto, numero)) {
        throw ERPException(wxString::Format(L"O campo \"%s\" precisa ser um número.", Nome()));
    }
    return numero;
}

Json NumberCtrl::Ler(void) const
{
    if (Vazio() && !Gravado().is_number()) {
        return SemValor();
    }
    const TextoNumero numero = LerDigitado(Texto());
    ConferirNumero(numero);
    if (Gravado().is_string()) {
        return numero.Texto(TextoDoJson(Gravado()).Contains(",") ? "," : ".").utf8_string();
    }

    // Numero com mais digitos do que o JSON guarda sem arredondar vira texto,
    // para nao perder nenhum.
    const wxString exato = numero.Texto(".");
    const Json lido = Converter(Json::parse(exato.utf8_string(), nullptr, false));
    TextoNumero guardado;
    const bool coube = lido.is_number() && LerTextoNumero(TextoDoJson(lido), guardado) && guardado.Texto(".") == exato;
    return coube ? lido : Json(exato.utf8_string());
}
