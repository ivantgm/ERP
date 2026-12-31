#pragma once

#include "ClassComplemento.h"
#include "FrameBasico.h"
#include <wx/grid.h>
#include <functional>
#include <vector>

// Pergunta o que faltou em uma nota autorizada, para a complementar: o preco certo ou a quantidade que faltou, item por
// item, ou em quais deles faltou imposto (ver ClassComplemento).
class FrameComplemento : public FrameBasico<wxDialog>
{
public:
    using Json = ClassComplemento::Json;
    using Acao = std::function<void(ClassComplemento::Tipo tipo, const std::vector<Decimal>& digitado)>;

    // Fecha quando "acao" terminar. Se ela lancar ERPException, a tela continua, com o que foi digitado.
    FrameComplemento(wxWindow* parent, const Json& original, bool muda_impostos, const Acao& acao);

private:
    const Json& itens;
    const Acao acao;
    std::vector<ClassComplemento::Tipo> tipos; // na ordem do m_rbxTipo
    std::vector<Decimal> digitado;
    wxRadioBox* m_rbxTipo;
    wxStaticText* m_lblExplica;
    wxGrid* m_grid;

    ClassComplemento::Tipo Escolhido(void) const { return tipos[m_rbxTipo->GetSelection()]; }
    void MudarTipo(void);
    void OnMudando(wxGridEvent& event);
    void OnTecla(wxKeyEvent& event);
    void Continuar(void);
};
