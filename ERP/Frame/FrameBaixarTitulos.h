#pragma once

#include "FramePesquisaTitulo.h"

// Base das telas que pagam e recebem as contas. E a pesquisa delas, que fica aberta: o botao de baixo,
// ou o Enter, baixa todas as linhas selecionadas (FrameBaixa), e o Baixas mostra os pagamentos da conta
// do cursor (FrameBaixasConta). As selecionadas tambem podem ser trocadas por outras (FrameRemanejar).
class FrameBaixarTitulos : public FramePesquisaTitulo
{
protected:
    FrameBaixarTitulos(wxWindow* parent, const wxString& layout, const char* tipo, std::shared_ptr<ClassDatabase> database);

    bool TemRegistros(void) override { return true; } // pode abrir antes da primeira conta
    void Escolher(void) override;

private:
    const bool pagar;

    std::vector<wxString> Escolhidas(void) const;
    wxString DoCursor(void) const; // lanca ERPException se nao houver
    void MostrarBaixas(void);
    void Remanejar(void);
    void MostrarRemanejamento(void);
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
