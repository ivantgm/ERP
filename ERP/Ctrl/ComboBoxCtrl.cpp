#include "ComboBoxCtrl.h"
#include "Util.h"
#include <algorithm>

ComboBoxCtrl::ComboBoxCtrl(wxWindow* parent, const Campo& campo, const Json& valor)
    : wxComboBox(parent, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxArrayString(), wxCB_DROPDOWN),
    JSONCtrl(campo, valor)
{
    const wxString texto = TextoDoJson(valor);
    maior = static_cast<int>(texto.length());
    int atual = wxNOT_FOUND;
    for (const Json& opcao : Opcoes(texto)) {
        const wxString caption = TextoDoAtributo(opcao, "caption");
        valores.push_back(TextoDoAtributo(opcao, "valor"));
        Append(caption);
        maior = std::max(maior, static_cast<int>(caption.length()));
        if (atual == wxNOT_FOUND && !texto.empty() && valores.back() == texto) {
            atual = static_cast<int>(valores.size()) - 1;
        }
    }
    if (atual != wxNOT_FOUND) {
        SetSelection(atual);
    }
    else {
        ChangeValue(texto);
    }
    Bind(wxEVT_TEXT, [this](wxCommandEvent&) { Alterou(); });
}

wxString ComboBoxCtrl::Texto(void) const
{
    const wxString texto = GetValue();
    const int escolhida = GetSelection();
    const int opcao = escolhida != wxNOT_FOUND && GetString(escolhida) == texto ? escolhida : FindString(texto, true);
    return opcao != wxNOT_FOUND ? valores[opcao] : texto;
}
