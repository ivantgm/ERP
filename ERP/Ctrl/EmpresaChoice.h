#pragma once

#include "ClassDatabase.h"
#include <wx/wx.h>
#include <vector>

// Lista das empresas do usuario, para filtrar uma consulta. A primeira opcao e "Todas".
class EmpresaChoice : public wxChoice
{
public:
    EmpresaChoice(wxWindow* parent, ClassDatabase& database) : wxChoice(parent, wxID_ANY)
    {
        Append("Todas");
        for (const auto& linha : database.Execute("SELECT e.id_pessoa, p.nome FROM empresa e JOIN pessoa p ON p.id = e.id_pessoa "
            "WHERE e.u_delete IS NULL ORDER BY p.nome").linhas) {
            ids.push_back(linha[0]);
            Append(linha[1]);
        }
        SetMinSize(FromDIP(wxSize(180, -1)));
        SetMaxSize(FromDIP(wxSize(260, -1)));
        SetSelection(0);
    }

    // Codigo da pessoa, como em movimento_financeiro.id_empresa. Vazio se todas.
    wxString Empresa(void) const { return GetSelection() <= 0 ? wxString() : ids[GetSelection() - 1]; }

private:
    std::vector<wxString> ids;
};
