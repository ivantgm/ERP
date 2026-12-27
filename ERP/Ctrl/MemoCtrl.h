#pragma once

#include "TextCtrl.h"
#include "Util.h"
#include <algorithm>

// Texto de varias linhas. "linhas", na estrutura, e a altura.
class MemoCtrl : public TextCtrl
{
public:
    MemoCtrl(wxWindow* parent, const Campo& campo, const Json& valor)
        : TextCtrl(parent, campo, valor, TextoDoJson(valor), wxTE_MULTILINE, wxSize(parent->FromDIP(50),
            std::max(TamanhoDoAtributo(*campo.no, "linhas"), 4) * parent->GetCharHeight() + parent->FromDIP(8)))
    {
    }

    // Sem selecionar: digitar por cima apagaria tudo sem querer.
    void Focar(void) override { SetFocus(); }
};
