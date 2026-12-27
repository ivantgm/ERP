#pragma once

#include "ClassConfig.h"
#include "ClassUsuario.h"
#include "FrameBasico.h"
#include <wx/wx.h>

// Login com escolha da conexao. ShowModal() devolve wxID_OK quando alguem entrou.
class FrameLogin : public FrameBasico<wxDialog>
{
public:
    FrameLogin(wxWindow* parent, ClassConfig& config);
    // Entra sem mostrar a tela, com o login salvo, enquanto o banco so tiver o
    // administrador. Se nao der, por qualquer motivo, devolve false sem avisar: a
    // tela aparece, e o Entrar mostra o erro.
    bool EntrarSozinho(void);

    const Sessao& GetSessao(void) const { return sessao; }

private:
    ClassConfig& config;
    std::vector<ConfigBanco> conexoes;
    Sessao sessao;
    wxChoice* m_conexao;
    wxTextCtrl* m_txtLogin;
    wxTextCtrl* m_txtSenha;
    wxCheckBox* m_salvarSenha;
    bool login_preenchido = false; // o usuario e a senha da tela vieram do config.db

    void CarregarConexoes(void);
    // Com "Salvar senha" marcado, o usuario e a senha ficam travados. Se faltar
    // algum dos dois, continuam livres para digitar.
    void TravarLogin(void);
    // Mostra o login salvo da conexao escolhida.
    void PreencherLogin(void);
    // Grava ou esquece o login, conforme a opcao "Salvar senha".
    void GuardarLogin(long long conexao, const wxString& usuario);
    // Aplica as atualizacoes que faltam. Devolve false se o usuario desistir ou se
    // for preciso perguntar e nao puder.
    bool AtualizarBanco(ClassDatabase& database, bool pode_perguntar);
    // Abre o banco e confere o usuario. Devolve false se AtualizarBanco() devolver
    // ou se for sozinho e houver mais usuarios. As falhas sao ERPException.
    bool Autenticar(const ConfigBanco& banco, bool sozinho);
    void OnConexoes(wxCommandEvent& event);
    void OnEntrar(wxCommandEvent& event);
};
