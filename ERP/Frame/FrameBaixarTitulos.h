#pragma once

#include "FramePesquisaTitulo.h"

// Base das telas que pagam e recebem as contas. E a pesquisa delas, que fica aberta: o botao de baixo,
// ou o Enter, baixa todas as linhas selecionadas (FrameBaixa), e o Baixas mostra os pagamentos da conta
// do cursor (FrameBaixasConta).
class FrameBaixarTitulos : public FramePesquisaTitulo
{
protected:
    FrameBaixarTitulos(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database);

    bool TemRegistros(void) override { return true; } // pode abrir antes da primeira conta
    void Escolher(void) override;

private:
    const bool pagar;

    void MostrarBaixas(void);
};

class FramePagarContas : public FrameBaixarTitulos
{
public:
    FramePagarContas(wxWindow* parent, std::shared_ptr<ClassDatabase> database) : FrameBaixarTitulos(parent, "conta_pagar", "P", database) {}
};

class FrameReceberContas : public FrameBaixarTitulos
{
public:
    FrameReceberContas(wxWindow* parent, std::shared_ptr<ClassDatabase> database) : FrameBaixarTitulos(parent, "conta_receber", "R", database) {}
};
