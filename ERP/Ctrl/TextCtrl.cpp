#include "TextCtrl.h"
#include "Util.h"
#include <algorithm>

using Json = JSONCtrl::Json;

TextCtrl::TextCtrl(wxWindow* parent, const Campo& campo, const Json& valor)
    : TextCtrl(parent, campo, valor, TextoDoJson(valor), 0)
{
}

TextCtrl::TextCtrl(wxWindow* parent, long estilo)
    : wxTextCtrl(parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, estilo)
{
}

TextCtrl::TextCtrl(wxWindow* parent, const Campo& campo, const Json& valor, const wxString& texto, long estilo,
    const wxSize& tamanho)
    : wxTextCtrl(parent, wxID_ANY, wxEmptyString, wxDefaultPosition,
        tamanho == wxDefaultSize ? parent->FromDIP(wxSize(50, -1)) : tamanho, estilo),
    JSONCtrl(campo, valor), mascara(valor.is_number() ? ClassMascara() : ClassMascara(*campo.no)),
    caixa(TextoDoAtributo(*campo.no, "caixa"))
{
    ChangeValue(mascara.Mostrar(texto)); // os dados podem estar sem os sinais
    if (Maximo() > 0 && IsSingleLine() && (!mascara.Existe() || mascara.Tamanho() > 0)) {
        SetMaxLength(Maximo()); // com varias mascaras, os sinais nao contam no tamanho. Com varias linhas, so o Conferir()
    }
    if (mascara.Existe()) { // so ao sair, para o formato nao mudar enquanto a pessoa digita
        Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& event) {
            TextCtrl::Formatar();
            event.Skip();
        });
    }
    Bind(wxEVT_TEXT, &TextCtrl::OnTexto, this);
}

int TextCtrl::Maximo(void) const
{
    return mascara.Tamanho() > 0 ? mascara.Tamanho() : TamanhoDoAtributo(No(), "tamanho_maximo");
}

int TextCtrl::Largura(void) const
{
    return std::max(static_cast<int>(GetValue().length()), std::min(Maximo(), 40));
}

void TextCtrl::Preencher(const Json& valor)
{
    ChangeValue(mascara.Mostrar(TextoDoJson(valor)));
}

void TextCtrl::Focar(void)
{
    SetFocus();
    SelectAll();
}

void TextCtrl::Formatar(void)
{
    const wxString formatado = mascara.Mostrar(GetValue());
    if (mascara.Existe() && formatado != GetValue()) {
        ChangeValue(formatado);
    }
}

wxString TextCtrl::TextoDoTamanho(void) const
{
    return mascara.Tamanho() > 0 ? GetValue() : mascara.Retirar(GetValue());
}

void TextCtrl::Conferir(void) const
{
    ConferirTamanho(TextoDoTamanho());
    mascara.Conferir(mascara.Mostrar(GetValue()), Nome());
}

Json TextCtrl::Ler(void) const
{
    const wxString original = TextoDoJson(Gravado());
    const wxString texto = mascara.Retirar(original) != original ? mascara.Mostrar(GetValue()) : mascara.ParaBanco(GetValue());
    return texto.empty() ? SemValor() : Json(texto.utf8_string());
}

void TextCtrl::OnTexto(wxCommandEvent&)
{
    if (mascara.Existe() || !caixa.empty()) {
        const wxString digitado = GetValue();
        wxString encaixado = mascara.Digitar(digitado);
        encaixado = caixa == "upper" ? encaixado.Upper() : caixa == "lower" ? encaixado.Lower() : encaixado;
        if (encaixado != digitado) {
            const bool no_fim = GetInsertionPoint() == GetLastPosition();
            const long posicao = GetInsertionPoint();
            ChangeValue(encaixado);
            SetInsertionPoint(no_fim ? GetLastPosition() : std::min(posicao, GetLastPosition()));
        }
    }
    Alterou();
}
