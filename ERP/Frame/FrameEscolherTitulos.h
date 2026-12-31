#pragma once

#include "FramePesquisaTitulo.h"

// Escolhe uma ou varias contas em aberto, a pagar ou a receber, para baixar com uma linha do extrato do banco.
class FrameEscolherTitulos : public FramePesquisaTitulo
{
public:
    FrameEscolherTitulos(wxWindow* parent, bool pagar, std::shared_ptr<ClassDatabase> database)
        : FramePesquisaTitulo(parent, pagar ? "conta_pagar" : "conta_receber", pagar ? "P" : "R", database) {}

    const std::vector<wxString>& Ids(void) const { return ids; }

protected:
    void Escolher(void) override
    {
        ids.clear();
        for (const int linha : Tabela()->LinhasEscolhidas()) {
            ids.push_back(Tabela()->GetCellValue(linha, 0));
        }
        if (!ids.empty()) {
            EndModal(wxID_OK);
        }
    }

private:
    std::vector<wxString> ids;
};
