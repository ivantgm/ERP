#include "ChoiceCtrl.h"
#include "Util.h"
#include <algorithm>

using Json = JSONCtrl::Json;

ChoiceCtrl::ChoiceCtrl(wxWindow* parent, const Campo& campo, const Json& valor)
    : wxChoice(parent, wxID_ANY), JSONCtrl(campo, valor)
{
    const wxString texto = TextoDoJson(valor);
    const Json opcoes = Opcoes(texto);
    if (!Marcado(No(), "requerido") && std::none_of(opcoes.begin(), opcoes.end(),
        [](const Json& opcao) { return TextoDoAtributo(opcao, "valor").empty(); })) {
        Adicionar(wxEmptyString, SemValor()); // para poder tirar a escolha
        if (texto.empty()) {
            SetSelection(0);
        }
    }
    for (const Json& opcao : opcoes) {
        const wxString texto_opcao = TextoDoAtributo(opcao, "valor");
        Adicionar(TextoDoAtributo(opcao, "caption"), ComoNosDados(texto_opcao));
        if (GetSelection() == wxNOT_FOUND && !valor.is_null() && texto_opcao == texto) {
            SetSelection(GetCount() - 1);
        }
    }
    if (GetSelection() == wxNOT_FOUND && !texto.empty()) {
        Adicionar(texto, valor); // valor que nao esta nas opcoes
        SetSelection(GetCount() - 1);
    }
    Bind(wxEVT_CHOICE, [this](wxCommandEvent&) { Alterou(); });
}

void ChoiceCtrl::Adicionar(const wxString& caption, const Json& valor)
{
    Append(caption);
    valores.push_back(valor);
    maior = std::max(maior, static_cast<int>(caption.length()));
}

bool ChoiceCtrl::Vazio(void) const
{
    return GetSelection() == wxNOT_FOUND || TextoDoJson(valores[GetSelection()]).empty();
}

void ChoiceCtrl::Escolher(const Json& valor)
{
    const auto opcao = std::find_if(valores.begin(), valores.end(),
        [&](const Json& item) { return TextoDoJson(item) == TextoDoJson(valor); });
    SetSelection(opcao != valores.end() ? static_cast<int>(opcao - valores.begin()) : wxNOT_FOUND);
}
