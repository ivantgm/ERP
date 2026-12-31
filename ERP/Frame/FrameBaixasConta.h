#pragma once

#include "ClassFinanceiro.h"
#include "FrameBasico.h"
#include "Grid.h"
#include <memory>

// Os pagamentos ou recebimentos de uma conta, tambem os das outras partes dela, e o botao para
// estornar.
class FrameBaixasConta : public FrameBasico<wxDialog>
{
public:
    // Lanca ERPException se ainda nao houver nenhum.
    FrameBaixasConta(wxWindow* parent, std::shared_ptr<ClassDatabase> database, bool pagar, const wxString& id);

    bool Estornou(void) const { return estornou; }

private:
    std::shared_ptr<ClassDatabase> database;
    ClassFinanceiro financeiro;
    const wxString id;
    bool estornou = false;
    Grid* m_grid;

    void Mostrar(void);
    void Estornar(void);
};
