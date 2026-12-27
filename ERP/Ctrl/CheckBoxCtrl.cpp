#include "CheckBoxCtrl.h"

using Json = JSONCtrl::Json;

CheckBoxCtrl::CheckBoxCtrl(wxWindow* parent, const Campo& campo, const Json& valor)
    : wxCheckBox(parent, wxID_ANY, wxControl::EscapeMnemonics(campo.nome)), JSONCtrl(campo, valor), par(Par(valor))
{
    SetValue(valor == (*par)[1]);
    Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { Alterou(); });
}

Json CheckBoxCtrl::ValorVazio(const Json& modelo)
{
    if (modelo.is_number()) {
        return 0;
    }
    return !modelo.is_string() ? Json(false) : modelo == "0" || modelo == "1" ? Json("0") : Json("N");
}

const std::vector<Json>* CheckBoxCtrl::Par(const Json& valor)
{
    static const std::vector<std::vector<Json>> PARES = { { false, true }, { 0, 1 }, { "N", "S" }, { "0", "1" } };
    for (const auto& par : PARES) {
        const bool mesmo_tipo = valor.is_null() || (valor.type_name() == std::string(par[0].type_name()));
        if (mesmo_tipo && (valor.is_null() || valor == par[0] || valor == par[1])) {
            return &par;
        }
    }
    return nullptr;
}
