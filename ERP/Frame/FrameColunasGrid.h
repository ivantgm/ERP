#pragma once

#include "FrameBasico.h"
#include "Grid.h"
#include <wx/checklst.h>
#include <vector>

// Escolhe as colunas que aparecem em um Grid, a ordem e o titulo delas.
class FrameColunasGrid : public FrameBasico<wxDialog>
{
public:
    // "guarda" diz se o ajuste continua valendo depois de fechar a tela.
    FrameColunasGrid(wxWindow* parent, const std::vector<ColunaGrid>& colunas, bool guarda);

    // Como ficaram, na ordem escolhida.
    const std::vector<ColunaGrid>& Colunas(void) const { return colunas; }

private:
    std::vector<ColunaGrid> colunas; // na ordem da lista
    wxCheckListBox* m_lista;
    wxTextCtrl* m_txtTitulo;
    wxButton* m_btnSubir;
    wxButton* m_btnDescer;

    void MostrarColuna(int item);
    void Escolher(int item);
    void Mover(int passo);
    void RestaurarPadrao(void);
    void OnOk(wxCommandEvent& event);
};
