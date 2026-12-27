#pragma once

#include "TextCtrl.h"

// CPF ou CNPJ, com as duas mascaras dele (ver ClassMascara). Invalido, nao deixa ir para outro
// campo nem gravar, a nao ser que ja estivesse gravado assim.
class CpfCnpjCtrl : public TextCtrl
{
public:
    using TextCtrl::TextCtrl;

    bool ConfereAoSair(void) const override { return true; }
    void Conferir(void) const override
    {
        if (Mudou()) {
            Mascara().Conferir(Mascara().Mostrar(GetValue()), Nome());
        }
        ConferirTamanho(TextoDoTamanho());
    }
};
