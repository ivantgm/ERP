#pragma once

#include "ClassException.h"
#include "NumberCtrl.h"

// Numero inteiro: nao aceita casas decimais.
class IntegerCtrl : public NumberCtrl
{
public:
    using NumberCtrl::NumberCtrl;

protected:
    bool ComTipo(void) const override { return true; }
    void ConferirNumero(const TextoNumero& numero) const override
    {
        if (!numero.fracao.empty()) {
            throw ERPException(wxString::Format(
                L"O campo \"%s\" precisa ser um número inteiro, sem casas decimais.", Nome()));
        }
    }
};
