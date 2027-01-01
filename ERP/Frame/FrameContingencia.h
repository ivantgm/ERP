#pragma once

#include "ClassEmissorNFe.h"
#include "FrameBasico.h"
#include <memory>
#include <vector>

class Grid;

// As NFC-e emitidas em contingencia que a Sefaz ainda nao autorizou, com o prazo de cada uma e as vencidas em vermelho. Daqui
// elas sao transmitidas. ShowModal() devolve wxID_OPEN se a pessoa quer abrir uma, a Escolhida().
class FrameContingencia : public FrameBasico<wxDialog>
{
public:
    // "abrir" diz se a tela de Notas fiscais pode trocar de nota agora. Lanca ERPException.
    FrameContingencia(wxWindow* parent, std::shared_ptr<ClassDatabase> database, bool abrir);

    const wxString& Escolhida(void) const { return escolhida; }

private:
    std::shared_ptr<ClassDatabase> database;
    std::vector<ClassEmissorNFe::Contingencia> notas; // na ordem da tabela
    wxString escolhida;
    Grid* m_grid;
    wxButton* m_btnTransmitir;
    wxStaticText* m_lblAviso;

    void Procurar(void);
    void Transmitir(void);
    void Abrir(void);
};
