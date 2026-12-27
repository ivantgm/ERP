#pragma once

#include "ClassConfig.h"
#include "FrameBasico.h"
#include <wx/wx.h>
#include <wx/spinctrl.h>

// Inclui ou altera uma conexao. Ao confirmar, grava no config.db.
class FrameConexao : public FrameBasico<wxDialog>
{
public:
    FrameConexao(wxWindow* parent, ClassConfig& config, const ConfigBanco& banco);
    const ConfigBanco& Banco(void) const { return banco; }

private:
    ClassConfig& config;
    ConfigBanco banco;
    wxTextCtrl* m_txtNome;
    wxChoice* m_tipo;
    wxPanel* m_painelSQLite;
    wxPanel* m_painelMySQL;
    wxTextCtrl* m_txtArquivo;
    wxTextCtrl* m_txtHost;
    wxSpinCtrl* m_spinPorta;
    wxTextCtrl* m_txtUsuario;
    wxTextCtrl* m_txtSenha;
    wxTextCtrl* m_txtBanco;
    wxCheckBox* m_chkSSL;

    wxPanel* CriarPainelSQLite(void);
    wxPanel* CriarPainelMySQL(void);
    void MostrarPainel(void);
    bool LerCampos(ConfigBanco& banco);
    void TestarConexao(const ConfigBanco& banco);

    void OnTipo(wxCommandEvent& event);
    void OnProcurar(wxCommandEvent& event);
    void OnTestar(wxCommandEvent& event);
    void OnSalvar(wxCommandEvent& event);
};
