#pragma once

#include "ClassParcelas.h"
#include "DateTextCtrl.h"
#include "FrameBasico.h"

class Grid;

// Experimenta uma condicao de pagamento com um valor e uma data, sem gravar nada.
class FrameTestarParcelas : public FrameBasico<wxDialog>
{
public:
    FrameTestarParcelas(wxWindow* parent, const ClassParcelas::Condicao& condicao);

private:
    const ClassParcelas::Condicao condicao;
    wxTextCtrl* m_txtValor;
    DateTextCtrl* m_txtBase;
    Grid* m_grid;
    wxStaticText* m_lblResumo;

    void Gerar(void); // lanca ERPException
};
