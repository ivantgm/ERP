#pragma once

#include "ClassConfig.h"
#include "FrameBasico.h"
#include <wx/wx.h>
#include <wx/listctrl.h>

// Lista das conexoes cadastradas. As alteracoes sao gravadas na hora.
class FrameConfigBanco : public FrameBasico<wxDialog>
{
public:
    FrameConfigBanco(wxWindow* parent, ClassConfig& config);

private:
    ClassConfig& config;
    std::vector<ConfigBanco> conexoes;
    wxListView* m_lista;
    wxButton* m_btnAlterar;
    wxButton* m_btnExcluir;
    wxButton* m_btnPadrao;

    // Recarrega a lista e seleciona a conexao indicada.
    void Carregar(long long id_selecionado);
    const ConfigBanco* Selecionada(void) const;
    void AtualizarBotoes(void);
    void Editar(const ConfigBanco& banco);
    void Alterar(void);

    void OnNova(wxCommandEvent& event);
    void OnExcluir(wxCommandEvent& event);
    void OnPadrao(wxCommandEvent& event);
};
