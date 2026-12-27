#pragma once

#include "TextCtrl.h"
#include "Util.h"
#include <algorithm>

// Senha. Vazia, a de um registro ja gravado nao muda: quem confere se falta e a ClassCadastro.
class PasswordCtrl : public TextCtrl
{
public:
    PasswordCtrl(wxWindow* parent, const Campo& campo, const Json& valor)
        : TextCtrl(parent, campo, valor, TextoDoJson(valor), wxTE_PASSWORD)
    {
    }

    static wxString TextoDaCelula(const Json& valor) { return TextoDoJson(valor).empty() ? "" : "********"; }

    int Largura(void) const override { return std::max(static_cast<int>(GetValue().length()), 20); }

protected:
    bool Requerido(void) const override { return false; }
};
