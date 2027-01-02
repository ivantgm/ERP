#pragma once

#include "ClassConfig.h"
#include "ClassUsuario.h"
#include "FrameBasico.h"
#include "PanelJson.h"
#include <wx/wx.h>
#include <wx/infobar.h>
#include <functional>
#include <memory>

class FramePrincipal : public FrameBasico<wxFrame>
{
public:
    FramePrincipal(std::shared_ptr<ClassConfig> config, const Sessao& sessao);

private:
    std::shared_ptr<ClassConfig> config;
    Sessao sessao;

    // Passa a usar a sessao, inclusive nos terminais abertos, e libera no menu so o
    // que o usuario pode.
    void SetSessao(const Sessao& sessao);

    // As NFC-e em contingencia que a Sefaz ainda nao autorizou: ao entrar e sempre que a janela volta para a frente.
    wxInfoBar* m_aviso;
    void AvisarContingencia(void);
    void VerContingencia(void);

    // Pede um arquivo JSON e mostra a janela que "criar" montar com ele.
    using FuncaoCriar = std::function<wxFrame*(const wxString& arquivo, const PanelJson::Json& dados)>;
    using FuncaoCriarForm = std::function<wxFrame*(const wxString& arquivo, const wxString& titulo,
        const PanelJson::Json& dados, const PanelJson::Json& estrutura)>;
    void AbrirJson(const wxString& titulo, const FuncaoCriar& criar);
    // Igual, e entrega tambem a estrutura do arquivo, ou null se ele nao tiver.
    void AbrirFormulario(const wxString& titulo, const FuncaoCriarForm& criar);

    void OnAbrirJson(wxCommandEvent& event);
    void OnAbrirCadastro(wxCommandEvent& event);
    void OnEstruturaJson(wxCommandEvent& event);
    void OnFecharJanela(wxCloseEvent& event);
    void OnGruposUsuarios(wxCommandEvent& event);
    void OnUsuarios(wxCommandEvent& event);
    void OnUF(wxCommandEvent& event);
    void OnMunicipios(wxCommandEvent& event);
    void OnPessoas(wxCommandEvent& event);
    void OnGrupos(wxCommandEvent& event);
    void OnFornecedores(wxCommandEvent& event);
    void OnTransportadoras(wxCommandEvent& event);
    void OnVendedores(wxCommandEvent& event);
    void OnClientes(wxCommandEvent& event);
    void OnEmpresas(wxCommandEvent& event);
    void OnCFOP(wxCommandEvent& event);
    void OnCNAE(wxCommandEvent& event);
    void OnCEP(wxCommandEvent& event);
    void OnAliquotasICMS(wxCommandEvent& event);
    void OnAliquotasIBSCBS(wxCommandEvent& event);
    void OnClassTrib(wxCommandEvent& event);
    void OnClassTribIS(wxCommandEvent& event);
    void OnFamiliasTributarias(wxCommandEvent& event);
    void OnNaturezasOperacao(wxCommandEvent& event);
    void OnNCM(wxCommandEvent& event);
    void OnCategorias(wxCommandEvent& event);
    void OnFamiliasProdutos(wxCommandEvent& event);
    void OnLocaisEstoque(wxCommandEvent& event);
    void OnPedidoCompra(wxCommandEvent& event);
    void OnEntregasPendentes(wxCommandEvent& event);
    void OnEntradaCompra(wxCommandEvent& event);
    void OnDevolucaoCompra(wxCommandEvent& event);
    void OnConferenciaCompra(wxCommandEvent& event);
    void OnLotes(wxCommandEvent& event);
    void OnMovimentosEstoque(wxCommandEvent& event);
    void OnContasPagar(wxCommandEvent& event);
    void OnContasReceber(wxCommandEvent& event);
    void OnPagarContas(wxCommandEvent& event);
    void OnReceberContas(wxCommandEvent& event);
    void OnExtratoContas(wxCommandEvent& event);
    void OnConciliacao(wxCommandEvent& event);
    void OnRegrasExtrato(wxCommandEvent& event);
    void OnFluxoCaixa(wxCommandEvent& event);
    void OnPosicaoPessoa(wxCommandEvent& event);
    void OnResultadoPlano(wxCommandEvent& event);
    void OnLancamentosAvulsos(wxCommandEvent& event);
    void OnTransferenciasContas(wxCommandEvent& event);
    void OnManifesto(wxCommandEvent& event);
    void OnInutilizacao(wxCommandEvent& event);
    void OnNotasFiscais(wxCommandEvent& event);
    void OnSaldoEstoque(wxCommandEvent& event);
    void OnMarcas(wxCommandEvent& event);
    void OnUnidades(wxCommandEvent& event);
    void OnProdutos(wxCommandEvent& event);
    void OnCEST(wxCommandEvent& event);
    void OnIPI(wxCommandEvent& event);
    void OnPisCofins(wxCommandEvent& event);
    void OnBancos(wxCommandEvent& event);
    void OnCarteirasCobranca(wxCommandEvent& event);
    void OnCentrosCusto(wxCommandEvent& event);
    void OnContasCorrentes(wxCommandEvent& event);
    void OnFeriados(wxCommandEvent& event);
    void OnFormasPagamento(wxCommandEvent& event);
    void OnCondicoesPagamento(wxCommandEvent& event);
    void OnPlanoContas(wxCommandEvent& event);
    void OnPovoarAleatorio(wxCommandEvent& event);
    void OnConversorNFe(wxCommandEvent& event);
    // Traz para frente o cadastro T, ou abre com "criar" se ele nao estiver aberto.
    template <class T>
    void AbrirCadastro(const std::function<T*(void)>& criar);
    void OnTrocarSessao(wxCommandEvent& event);
    void OnExit(wxCommandEvent& event);
    void OnTerminalSQL(wxCommandEvent& event);
    void OnConfigBanco(wxCommandEvent& event);
    void OnAjuda(wxCommandEvent& event);
    void OnAbout(wxCommandEvent& event);
};
