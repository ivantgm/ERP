#pragma once

#include "ClassException.h"
#include "NumberCtrl.h"

// Numero decimal, mostrado com a "precisao" da estrutura.
class DoubleCtrl : public NumberCtrl
{
public:
    using NumberCtrl::NumberCtrl;

protected:
    bool ComTipo(void) const override { return true; }
    // "1.234" tanto pode ser mil duzentos e trinta e quatro como 1,234.
    void ConferirMilhares(const wxString& texto) const override
    {
        if (!texto.Contains(",") && texto.Freq('.') == 1) {
            throw ERPException(wxString::Format(L"No campo \"%s\", use a vírgula para as casas decimais e "
                L"não separe os milhares com ponto.", Nome()));
        }
    }
    Json Converter(const Json& numero) const override { return numero.is_number() ? Json(numero.get<double>()) : numero; }
};
