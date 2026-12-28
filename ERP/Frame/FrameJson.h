#pragma once

#include "FrameBasico.h"
#include "PanelJson.h"

// Janela com o formulario de um JSON, montado pelo PanelJson. O Salvar fica
// ligado quando algo muda. Cancelar descarta tudo, inclusive o que foi salvo nos
// itens abertos a partir dela.
class FrameJson : public FrameBasico<wxFrame>
{
public:
    // Recebe os dados alterados. Falha por ERPException; devolve false se o
    // usuario desistir, e a janela continua aberta.
    using FuncaoSalvar = std::function<bool(const PanelJson::Json&)>;

    // Lanca ERPException se os dados nao forem um objeto nem uma lista.
    FrameJson(wxWindow* parent, const wxString& titulo, const PanelJson::Json& dados,
        const PanelJson::Json& estrutura, FuncaoSalvar salvar,
        PanelJson::FuncoesLookup lookups = {});

    bool Alterado(void) const { return m_formulario->Alterado(); }
    void SetCaminho(const wxString& caminho) { m_formulario->SetCaminho(caminho); }
    void SetRegistro(const wxString& caminho) { m_formulario->SetRegistro(caminho); }
    void SetBuscar(PanelJson::FuncaoBuscar funcao) { m_formulario->SetBuscar(std::move(funcao)); }
    void SetLerArquivo(JSONCtrl::FuncaoLerArquivo funcao) { m_formulario->SetLerArquivo(std::move(funcao)); }
    void SetFuncoesItem(PanelJson::FuncoesItem funcoes) { m_formulario->SetFuncoesItem(std::move(funcoes)); }
    PanelJson& Formulario(void) { return *m_formulario; }
    void PermitirEdicao(bool permitir) { m_formulario->PermitirEdicao(permitir); }
    // Secao do manual definida na estrutura ("ajuda" da raiz) ou, sem ela, a da classe.
    wxString SecaoAjuda(void) const override { return secao.empty() ? FrameBasico::SecaoAjuda() : secao; }
    // Liga o Esc ao Cancelar, para os itens de uma tabela. Desligado, porque o Cancelar nao
    // pergunta, e em um arquivo aberto uma tecla descartaria tudo.
    void SetEscCancela(bool cancela) { esc_cancela = cancela; }
    void FocarPrimeiroCampo(void) { m_formulario->FocarPrimeiroCampo(); }
    void TrazerParaFrente(void);

protected:
    wxButton* BotaoEsc(void) const override { return esc_cancela ? m_btnCancelar : nullptr; }

private:
    bool esc_cancela = false;
    FuncaoSalvar salvar;
    wxString secao;
    PanelJson* m_formulario;
    wxButton* m_btnSalvar;
    wxButton* m_btnCancelar;

    void OnSalvar(wxCommandEvent& event);
    void OnFecharJanela(wxCloseEvent& event);
};
