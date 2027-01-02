#include "FramePrincipal.h"
#include "ClassEmissorNFe.h"
#include "ClassPovoar.h"
#include "ClassMenu.h"
#include "FrameCadastro.h"
#include "FrameCadastroAliquotaIBSCBS.h"
#include "FrameCadastroAliquotaICMS.h"
#include "FrameCadastroBanco.h"
#include "FrameCadastroCEP.h"
#include "FrameCadastroCEST.h"
#include "FrameCadastroCFOP.h"
#include "FrameCadastroCNAE.h"
#include "FrameCadastroCarteiraCobranca.h"
#include "FrameCadastroCategoria.h"
#include "FrameCadastroCentroCusto.h"
#include "FrameCadastroClassTrib.h"
#include "FrameCadastroClassTribIS.h"
#include "FrameCadastroCliente.h"
#include "FrameCadastroContaCorrente.h"
#include "FrameCadastroCompra.h"
#include "FrameCadastroDevolucaoCompra.h"
#include "FrameCadastroContaPagar.h"
#include "FrameCadastroContaReceber.h"
#include "FrameCadastroEmpresa.h"
#include "FrameCadastroFamiliaTributaria.h"
#include "FrameCadastroFeriado.h"
#include "FrameCadastroExtratoClassificacao.h"
#include "FrameCadastroCondicaoPagamento.h"
#include "FrameCadastroFormaPagamento.h"
#include "FrameCadastroFornecedor.h"
#include "FrameCadastroGrupo.h"
#include "FrameCadastroGrupoUsuario.h"
#include "FrameCadastroIPI.h"
#include "FrameCadastroMunicipio.h"
#include "FrameCadastroNCM.h"
#include "FrameCadastroNaturezaOperacao.h"
#include "FrameCadastroPedidoCompra.h"
#include "FrameCadastroPessoa.h"
#include "FrameCadastroPisCofins.h"
#include "FrameCadastroPlanoContas.h"
#include "FrameCadastroProduto.h"
#include "FrameCadastroProdutoFamilia.h"
#include "FrameCadastroTransportadora.h"
#include "FrameCadastroUF.h"
#include "FrameCadastroLocalEstoque.h"
#include "FrameCadastroMarca.h"
#include "FrameCadastroMovimentoEstoque.h"
#include "FrameCadastroNotaFiscal.h"
#include "FrameBaixarTitulos.h"
#include "FrameCadastroLancamentoAvulso.h"
#include "FrameCadastroTransferenciaConta.h"
#include "FrameConciliacao.h"
#include "FrameExtratoConta.h"
#include "FrameFluxoCaixa.h"
#include "FramePosicaoPessoa.h"
#include "FrameResultadoPlano.h"
#include "FrameInutilizacao.h"
#include "FrameManifesto.h"
#include "FrameCadastroProdutoLote.h"
#include "FramePesquisaConferencia.h"
#include "FramePesquisaEntregaPendente.h"
#include "FramePesquisaSaldoEstoque.h"
#include "FrameCadastroUnidade.h"
#include "FrameCadastroUsuario.h"
#include "FrameCadastroVendedor.h"
#include "FrameConfigBanco.h"
#include "FrameConversorNFe.h"
#include "FrameEstrutura.h"
#include "FrameJson.h"
#include "FrameLogin.h"
#include "FrameSobre.h"
#include "FrameTerminalSQL.h"
#include <wx/filedlg.h>
#include <wx/filename.h>

static void PreencherMenu(wxMenu* menu, const std::vector<ItemMenu>& itens)
{
    for (const ItemMenu& item : itens) {
        if (item.so_permissao) {
            continue;
        }
        if (item.chave.empty()) {
            menu->AppendSeparator();
        }
        else if (!item.itens.empty()) {
            wxMenu* submenu = new wxMenu;
            PreencherMenu(submenu, item.itens);
            menu->AppendSubMenu(submenu, item.texto, item.dica);
        }
        else {
            menu->Append(item.id, item.texto, item.dica);
        }
    }
}

// Um item so fica liberado se o menu em que ele esta tambem estiver.
static void AplicarPermissoes(wxMenu* menu, const std::vector<ItemMenu>& itens, const Usuario& usuario, bool pai)
{
    size_t posicao = 0; // na mesma ordem de PreencherMenu()
    for (const ItemMenu& do_sistema : itens) {
        if (do_sistema.so_permissao) {
            continue;
        }
        wxMenuItem* item = menu->FindItemByPosition(posicao++);
        if (do_sistema.chave.empty()) {
            continue;
        }
        const bool pode = pai && usuario.Pode(do_sistema.chave);
        item->Enable(pode);
        if (item->IsSubMenu()) {
            AplicarPermissoes(item->GetSubMenu(), do_sistema.itens, usuario, pode);
        }
    }
}

void FramePrincipal::AbrirJson(const wxString& titulo, const FuncaoCriar& criar)
{
    wxFileDialog dialogo(this, titulo, wxEmptyString, wxEmptyString,
        "Arquivo JSON (*.json)|*.json|Todos os arquivos (*.*)|*.*", wxFD_OPEN | wxFD_FILE_MUST_EXIST);
    if (dialogo.ShowModal() != wxID_OK) {
        return;
    }
    try {
        wxBusyCursor ampulheta;
        const wxString arquivo = dialogo.GetPath();
        criar(arquivo, LerJson(arquivo))->Show();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FramePrincipal::AbrirFormulario(const wxString& titulo, const FuncaoCriarForm& criar)
{
    AbrirJson(titulo, [this, &criar](const wxString& arquivo, const PanelJson::Json& dados) {
        const PanelJson::Json gravada = ClassEstrutura::Ler(arquivo);
        if (gravada.is_null()) {
            return criar(arquivo, wxFileName(arquivo).GetFullName(), dados, gravada);
        }
        // Confere a estrutura e completa com os campos que so existem nos dados.
        ClassEstrutura estrutura(dados, gravada, wxFileName(arquivo).GetName());
        try {
            estrutura.CarregarOpcoes(*sessao.database);
        }
        catch (const ERPException& e) {
            // O formulario abre assim mesmo: o campo so fica sem as opcoes.
            wxMessageBox(e.Mensagem(), L"Atenção", wxOK | wxICON_WARNING, this);
        }
        const PanelJson::Json& raiz = estrutura.Raiz();
        return criar(arquivo, wxString::FromUTF8(raiz.value("caption", "")), dados, raiz);
    });
}

void FramePrincipal::OnAbrirJson(wxCommandEvent& event)
{
    AbrirFormulario("Abrir Arquivo Json", [this](const wxString& arquivo, const wxString& titulo,
        const PanelJson::Json& dados, const PanelJson::Json& estrutura) {
        return new FrameJson(this, titulo, dados, estrutura, [arquivo](const PanelJson::Json& novos) {
            if (wxMessageBox(wxString::Format(L"Deseja gravar as alterações no arquivo \"%s\"?", arquivo),
                    L"Confirmação", wxYES_NO | wxICON_QUESTION, wxGetActiveWindow()) != wxYES) {
                return false;
            }
            GravarJson(arquivo, novos);
            return true;
        });
    });
}

void FramePrincipal::OnAbrirCadastro(wxCommandEvent& event)
{
    AbrirFormulario("Abrir Cadastro Json", [this](const wxString&, const wxString& titulo,
        const PanelJson::Json& dados, const PanelJson::Json& estrutura) {
        return new FrameCadastro(this, titulo, dados, estrutura);
    });
}

FramePrincipal::FramePrincipal(std::shared_ptr<ClassConfig> config, const Sessao& sessao)
    : FrameBasico(nullptr, wxID_ANY, "ERP", wxDefaultPosition, wxSize(900, 600)), config(config)
{
    wxMenuBar* menuBar = new wxMenuBar;
    for (const ItemMenu& item : MenuDoSistema()) {
        wxMenu* menu = new wxMenu;
        PreencherMenu(menu, item.itens);
        menuBar->Append(menu, item.texto);
    }
    SetMenuBar(menuBar);

    CreateStatusBar(2);
    const int larguras[] = { -1, -3 };
    SetStatusWidths(2, larguras);
    SetBackgroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_APPWORKSPACE));

    Bind(wxEVT_MENU, &FramePrincipal::OnAbrirJson, this, ID_AbrirJson);
    Bind(wxEVT_MENU, &FramePrincipal::OnAbrirCadastro, this, ID_AbrirCadastro);
    Bind(wxEVT_MENU, &FramePrincipal::OnEstruturaJson, this, ID_EstruturaJson);
    Bind(wxEVT_MENU, &FramePrincipal::OnGruposUsuarios, this, ID_GruposUsuarios);
    Bind(wxEVT_MENU, &FramePrincipal::OnUsuarios, this, ID_Usuarios);
    Bind(wxEVT_MENU, &FramePrincipal::OnUF, this, ID_UF);
    Bind(wxEVT_MENU, &FramePrincipal::OnMunicipios, this, ID_Municipios);
    Bind(wxEVT_MENU, &FramePrincipal::OnPessoas, this, ID_Pessoas);
    Bind(wxEVT_MENU, &FramePrincipal::OnGrupos, this, ID_Grupos);
    Bind(wxEVT_MENU, &FramePrincipal::OnFornecedores, this, ID_Fornecedores);
    Bind(wxEVT_MENU, &FramePrincipal::OnTransportadoras, this, ID_Transportadoras);
    Bind(wxEVT_MENU, &FramePrincipal::OnVendedores, this, ID_Vendedores);
    Bind(wxEVT_MENU, &FramePrincipal::OnClientes, this, ID_Clientes);
    Bind(wxEVT_MENU, &FramePrincipal::OnEmpresas, this, ID_Empresas);
    Bind(wxEVT_MENU, &FramePrincipal::OnCFOP, this, ID_CFOP);
    Bind(wxEVT_MENU, &FramePrincipal::OnCNAE, this, ID_CNAE);
    Bind(wxEVT_MENU, &FramePrincipal::OnAliquotasICMS, this, ID_AliquotasICMS);
    Bind(wxEVT_MENU, &FramePrincipal::OnAliquotasIBSCBS, this, ID_AliquotasIBSCBS);
    Bind(wxEVT_MENU, &FramePrincipal::OnClassTrib, this, ID_ClassTrib);
    Bind(wxEVT_MENU, &FramePrincipal::OnClassTribIS, this, ID_ClassTribIS);
    Bind(wxEVT_MENU, &FramePrincipal::OnFamiliasTributarias, this, ID_FamiliasTributarias);
    Bind(wxEVT_MENU, &FramePrincipal::OnNaturezasOperacao, this, ID_NaturezasOperacao);
    Bind(wxEVT_MENU, &FramePrincipal::OnNCM, this, ID_NCM);
    Bind(wxEVT_MENU, &FramePrincipal::OnCategorias, this, ID_Categorias);
    Bind(wxEVT_MENU, &FramePrincipal::OnFamiliasProdutos, this, ID_FamiliasProdutos);
    Bind(wxEVT_MENU, &FramePrincipal::OnLocaisEstoque, this, ID_LocaisEstoque);
    Bind(wxEVT_MENU, &FramePrincipal::OnPedidoCompra, this, ID_PedidoCompra);
    Bind(wxEVT_MENU, &FramePrincipal::OnEntregasPendentes, this, ID_EntregasPendentes);
    Bind(wxEVT_MENU, &FramePrincipal::OnEntradaCompra, this, ID_EntradaCompra);
    Bind(wxEVT_MENU, &FramePrincipal::OnDevolucaoCompra, this, ID_DevolucaoCompra);
    Bind(wxEVT_MENU, &FramePrincipal::OnConferenciaCompra, this, ID_ConferenciaCompra);
    Bind(wxEVT_MENU, &FramePrincipal::OnLotes, this, ID_Lotes);
    Bind(wxEVT_MENU, &FramePrincipal::OnMovimentosEstoque, this, ID_MovimentosEstoque);
    Bind(wxEVT_MENU, &FramePrincipal::OnContasPagar, this, ID_ContasPagar);
    Bind(wxEVT_MENU, &FramePrincipal::OnContasReceber, this, ID_ContasReceber);
    Bind(wxEVT_MENU, &FramePrincipal::OnPagarContas, this, ID_PagarContas);
    Bind(wxEVT_MENU, &FramePrincipal::OnReceberContas, this, ID_ReceberContas);
    Bind(wxEVT_MENU, &FramePrincipal::OnExtratoContas, this, ID_ExtratoContas);
    Bind(wxEVT_MENU, &FramePrincipal::OnConciliacao, this, ID_Conciliacao);
    Bind(wxEVT_MENU, &FramePrincipal::OnRegrasExtrato, this, ID_RegrasExtrato);
    Bind(wxEVT_MENU, &FramePrincipal::OnFluxoCaixa, this, ID_FluxoCaixa);
    Bind(wxEVT_MENU, &FramePrincipal::OnPosicaoPessoa, this, ID_PosicaoPessoa);
    Bind(wxEVT_MENU, &FramePrincipal::OnResultadoPlano, this, ID_ResultadoPlano);
    Bind(wxEVT_MENU, &FramePrincipal::OnLancamentosAvulsos, this, ID_LancamentosAvulsos);
    Bind(wxEVT_MENU, &FramePrincipal::OnTransferenciasContas, this, ID_TransferenciasContas);
    Bind(wxEVT_MENU, &FramePrincipal::OnManifesto, this, ID_Manifesto);
    Bind(wxEVT_MENU, &FramePrincipal::OnInutilizacao, this, ID_Inutilizacao);
    Bind(wxEVT_MENU, &FramePrincipal::OnNotasFiscais, this, ID_NotasFiscais);
    Bind(wxEVT_MENU, &FramePrincipal::OnSaldoEstoque, this, ID_SaldoEstoque);
    Bind(wxEVT_MENU, &FramePrincipal::OnMarcas, this, ID_Marcas);
    Bind(wxEVT_MENU, &FramePrincipal::OnUnidades, this, ID_Unidades);
    Bind(wxEVT_MENU, &FramePrincipal::OnProdutos, this, ID_Produtos);
    Bind(wxEVT_MENU, &FramePrincipal::OnCEST, this, ID_CEST);
    Bind(wxEVT_MENU, &FramePrincipal::OnIPI, this, ID_IPI);
    Bind(wxEVT_MENU, &FramePrincipal::OnPisCofins, this, ID_PisCofins);
    Bind(wxEVT_MENU, &FramePrincipal::OnBancos, this, ID_Bancos);
    Bind(wxEVT_MENU, &FramePrincipal::OnCarteirasCobranca, this, ID_CarteirasCobranca);
    Bind(wxEVT_MENU, &FramePrincipal::OnCentrosCusto, this, ID_CentrosCusto);
    Bind(wxEVT_MENU, &FramePrincipal::OnContasCorrentes, this, ID_ContasCorrentes);
    Bind(wxEVT_MENU, &FramePrincipal::OnFeriados, this, ID_Feriados);
    Bind(wxEVT_MENU, &FramePrincipal::OnFormasPagamento, this, ID_FormasPagamento);
    Bind(wxEVT_MENU, &FramePrincipal::OnCondicoesPagamento, this, ID_CondicoesPagamento);
    Bind(wxEVT_MENU, &FramePrincipal::OnPlanoContas, this, ID_PlanoContas);
    Bind(wxEVT_MENU, &FramePrincipal::OnPovoarAleatorio, this, ID_PovoarAleatorio);
    Bind(wxEVT_MENU, &FramePrincipal::OnConversorNFe, this, ID_ConversorNFe);
    Bind(wxEVT_MENU, &FramePrincipal::OnCEP, this, ID_CEP);
    Bind(wxEVT_MENU, &FramePrincipal::OnTrocarSessao, this, ID_TrocarSessao);
    Bind(wxEVT_MENU, &FramePrincipal::OnExit, this, wxID_EXIT);
    Bind(wxEVT_MENU, &FramePrincipal::OnTerminalSQL, this, ID_TerminalSQL);
    Bind(wxEVT_MENU, &FramePrincipal::OnConfigBanco, this, ID_ConfigBanco);
    Bind(wxEVT_MENU, &FramePrincipal::OnAjuda, this, ID_Ajuda);
    Bind(wxEVT_MENU, &FramePrincipal::OnAbout, this, wxID_ABOUT);
    Bind(wxEVT_CLOSE_WINDOW, &FramePrincipal::OnFecharJanela, this);

    m_aviso = new wxInfoBar(this);
    m_aviso->AddButton(wxID_VIEW_DETAILS, "Ver as notas");
    m_aviso->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { VerContingencia(); }, wxID_VIEW_DETAILS);
    wxBoxSizer* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(m_aviso, 0, wxEXPAND);
    SetSizer(sizer);
    Bind(wxEVT_ACTIVATE, [this](wxActivateEvent& event) {
        event.Skip();
        if (event.GetActive()) {
            CallAfter([this] { AvisarContingencia(); });
        }
    });

    SetSessao(sessao);
    Centre();
}

void FramePrincipal::SetSessao(const Sessao& sessao)
{
    this->sessao = sessao;
    SetStatusText(wxString::Format(L"Usuário: %s", sessao.usuario.login), 0);
    SetStatusText(sessao.conexao + " - " + sessao.database->Descricao(), 1);

    const std::vector<ItemMenu>& menus = MenuDoSistema();
    for (size_t i = 0; i < menus.size(); i++) {
        const bool pode = sessao.usuario.Pode(menus[i].chave);
        AplicarPermissoes(GetMenuBar()->GetMenu(i), menus[i].itens, sessao.usuario, pode);
        GetMenuBar()->EnableTop(i, pode);
    }

    for (wxWindow* janela : GetChildren()) {
        if (FrameTerminalSQL* terminal = dynamic_cast<FrameTerminalSQL*>(janela)) {
            terminal->SetDatabase(sessao.database);
        }
        else if (FrameEstrutura* estrutura = dynamic_cast<FrameEstrutura*>(janela)) {
            estrutura->SetDatabase(sessao.database);
        }
    }
    AvisarContingencia();
}

void FramePrincipal::AvisarContingencia(void)
{
    ClassEmissorNFe::Alerta alerta;
    try {
        if (sessao.usuario.Pode("notas_fiscais") && sessao.usuario.Pode("emitir_nota")) {
            alerta = ClassEmissorNFe::Avisar(*sessao.database);
        }
    }
    catch (const ERPException& e) { // o resto do ERP continua funcionando
        alerta.texto = L"Não foi possível conferir as notas em contingência. " + e.Mensagem();
    }
    if (!alerta.texto.empty()) {
        m_aviso->ShowMessage(alerta.texto, alerta.vencida ? wxICON_ERROR : wxICON_WARNING);
    }
    else if (m_aviso->IsShown()) {
        m_aviso->Dismiss();
    }
}

void FramePrincipal::VerContingencia(void)
{
    AbrirCadastro<FrameCadastroNotaFiscal>([this] { return new FrameCadastroNotaFiscal(this, sessao.database); });
    for (wxWindow* janela : GetChildren()) {
        FrameCadastroNotaFiscal* notas = dynamic_cast<FrameCadastroNotaFiscal*>(janela);
        if (notas && !notas->IsBeingDeleted()) {
            try {
                notas->VerContingencia();
            }
            catch (const ERPException& e) {
                wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, notas);
            }
            return;
        }
    }
}

void FramePrincipal::OnEstruturaJson(wxCommandEvent& event)
{
    AbrirJson("Estrutura Json", [this](const wxString& arquivo, const PanelJson::Json& dados) -> wxFrame* {
        if (ClassEstrutura::EhArquivoEstrutura(arquivo)) {
            throw ERPException(L"Escolha o JSON de dados. A estrutura dele é carregada junto, se já existir.");
        }
        // Uma janela para cada arquivo, para uma nao gravar por cima da outra.
        for (wxWindow* janela : GetChildren()) {
            FrameEstrutura* aberta = dynamic_cast<FrameEstrutura*>(janela);
            if (aberta && !aberta->IsBeingDeleted() && wxFileName(aberta->ArquivoDados()).SameAs(wxFileName(arquivo))) {
                aberta->Restore();
                aberta->Raise();
                return aberta;
            }
        }
        return new FrameEstrutura(this, arquivo, dados, sessao.database);
    });
}

void FramePrincipal::OnTrocarSessao(wxCommandEvent& event)
{
    FrameLogin dialogo(this, *config);
    if (dialogo.ShowModal() != wxID_OK) {
        return;
    }
    // O registro aberto em um cadastro e do banco anterior, e as outras janelas
    // podem nao ser permitidas para quem entrou. Se o usuario nao quiser fechar
    // uma que esta editando, continua tudo como estava.
    const Usuario& usuario = dialogo.GetSessao().usuario;
    const auto fechar = [&](wxWindow* janela) {
        return dynamic_cast<FrameCadastro*>(janela) || dynamic_cast<FrameManifesto*>(janela) || dynamic_cast<FrameInutilizacao*>(janela) ||
            dynamic_cast<FrameBaixarTitulos*>(janela) || dynamic_cast<FrameExtratoConta*>(janela) ||
            dynamic_cast<FrameConciliacao*>(janela) || dynamic_cast<FrameConsulta*>(janela) || dynamic_cast<FramePosicaoPessoa*>(janela) ||
            (dynamic_cast<FrameTerminalSQL*>(janela) && !usuario.Pode("terminal_sql")) ||
            (dynamic_cast<FrameEstrutura*>(janela) && !usuario.Pode("estrutura_json")) ||
            (dynamic_cast<FrameConversorNFe*>(janela) && !usuario.Pode("conversor_nfe")) ||
            (dynamic_cast<FrameJson*>(janela) && !usuario.Pode("abrir_arquivo_json"));
    };
    const wxWindowList janelas = GetChildren();
    for (wxWindow* janela : janelas) {
        if (fechar(janela) && !janela->IsBeingDeleted() && !janela->Close()) {
            return;
        }
    }
    SetSessao(dialogo.GetSessao());
}

template <class T>
void FramePrincipal::AbrirCadastro(const std::function<T*(void)>& criar)
{
    for (wxWindow* janela : GetChildren()) {
        T* aberta = dynamic_cast<T*>(janela);
        // A classe exata: um cadastro que herda de pessoa nao e o de pessoas.
        if (aberta && typeid(*aberta) == typeid(T) && !aberta->IsBeingDeleted()) {
            aberta->Restore();
            aberta->Raise();
            return;
        }
    }
    try {
        criar()->Show();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FramePrincipal::OnGruposUsuarios(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroGrupoUsuario>([this] { return new FrameCadastroGrupoUsuario(this, sessao.database); });
}

void FramePrincipal::OnUsuarios(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroUsuario>([this] { return new FrameCadastroUsuario(this, sessao.database, sessao.usuario); });
}

void FramePrincipal::OnUF(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroUF>([this] { return new FrameCadastroUF(this, sessao.database); });
}

void FramePrincipal::OnMunicipios(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroMunicipio>([this] { return new FrameCadastroMunicipio(this, sessao.database); });
}

void FramePrincipal::OnPessoas(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroPessoa>([this] { return new FrameCadastroPessoa(this, sessao.database); });
}

void FramePrincipal::OnGrupos(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroGrupo>([this] { return new FrameCadastroGrupo(this, sessao.database); });
}

void FramePrincipal::OnFornecedores(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroFornecedor>([this] { return new FrameCadastroFornecedor(this, sessao.database); });
}

void FramePrincipal::OnTransportadoras(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroTransportadora>([this] { return new FrameCadastroTransportadora(this, sessao.database); });
}

void FramePrincipal::OnClientes(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroCliente>([this] { return new FrameCadastroCliente(this, sessao.database); });
}

void FramePrincipal::OnEmpresas(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroEmpresa>([this] { return new FrameCadastroEmpresa(this, sessao.database); });
}

void FramePrincipal::OnVendedores(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroVendedor>([this] { return new FrameCadastroVendedor(this, sessao.database); });
}

void FramePrincipal::OnCFOP(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroCFOP>([this] { return new FrameCadastroCFOP(this, sessao.database); });
}

void FramePrincipal::OnCNAE(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroCNAE>([this] { return new FrameCadastroCNAE(this, sessao.database); });
}

void FramePrincipal::OnCEP(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroCEP>([this] { return new FrameCadastroCEP(this, sessao.database); });
}

void FramePrincipal::OnAliquotasICMS(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroAliquotaICMS>([this] { return new FrameCadastroAliquotaICMS(this, sessao.database); });
}

void FramePrincipal::OnAliquotasIBSCBS(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroAliquotaIBSCBS>([this] { return new FrameCadastroAliquotaIBSCBS(this, sessao.database); });
}

void FramePrincipal::OnClassTrib(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroClassTrib>([this] { return new FrameCadastroClassTrib(this, sessao.database); });
}

void FramePrincipal::OnClassTribIS(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroClassTribIS>([this] { return new FrameCadastroClassTribIS(this, sessao.database); });
}

void FramePrincipal::OnFamiliasTributarias(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroFamiliaTributaria>([this] { return new FrameCadastroFamiliaTributaria(this, sessao.database); });
}

void FramePrincipal::OnNaturezasOperacao(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroNaturezaOperacao>([this] { return new FrameCadastroNaturezaOperacao(this, sessao.database); });
}

void FramePrincipal::OnNCM(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroNCM>([this] { return new FrameCadastroNCM(this, sessao.database); });
}

void FramePrincipal::OnCategorias(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroCategoria>([this] { return new FrameCadastroCategoria(this, sessao.database); });
}

void FramePrincipal::OnFamiliasProdutos(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroProdutoFamilia>([this] { return new FrameCadastroProdutoFamilia(this, sessao.database); });
}

void FramePrincipal::OnProdutos(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroProduto>([this] { return new FrameCadastroProduto(this, sessao.database); });
}

void FramePrincipal::OnLocaisEstoque(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroLocalEstoque>([this] { return new FrameCadastroLocalEstoque(this, sessao.database); });
}

void FramePrincipal::OnPedidoCompra(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroPedidoCompra>([this] { return new FrameCadastroPedidoCompra(this, sessao.database); });
}

void FramePrincipal::OnEntregasPendentes(wxCommandEvent& event)
{
    try {
        FramePesquisaEntregaPendente(this, sessao.database).ShowModal();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), L"Atenção", wxOK | wxICON_INFORMATION, this);
    }
}

void FramePrincipal::OnEntradaCompra(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroCompra>([this] { return new FrameCadastroCompra(this, sessao.database); });
    const wxString nota = event.GetString(); // do manifesto, pelo Dar entrada da tela dele, ou do pedido de compra
    if (nota.empty()) {
        return;
    }
    for (wxWindow* janela : GetChildren()) {
        FrameCadastroCompra* compras = dynamic_cast<FrameCadastroCompra*>(janela);
        if (compras && !compras->IsBeingDeleted()) {
            if (nota.Contains("=")) {
                compras->AbrirPedido(nota);
            }
            else {
                compras->DarEntrada(nota);
            }
            return;
        }
    }
}

void FramePrincipal::OnDevolucaoCompra(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroDevolucaoCompra>([this] { return new FrameCadastroDevolucaoCompra(this, sessao.database); });
    const wxString compra = event.GetString(); // da entrada de compra, pelo Devolver da tela dela
    if (compra.empty()) {
        return;
    }
    for (wxWindow* janela : GetChildren()) {
        FrameCadastroDevolucaoCompra* devolucoes = dynamic_cast<FrameCadastroDevolucaoCompra*>(janela);
        if (devolucoes && !devolucoes->IsBeingDeleted()) {
            devolucoes->Devolver(compra);
            return;
        }
    }
}

void FramePrincipal::OnConferenciaCompra(wxCommandEvent& event)
{
    try {
        FramePesquisaConferencia(this, sessao.database).ShowModalTodos();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), L"Atenção", wxOK | wxICON_INFORMATION, this);
    }
}

void FramePrincipal::OnLotes(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroProdutoLote>([this] { return new FrameCadastroProdutoLote(this, sessao.database); });
}

void FramePrincipal::OnMovimentosEstoque(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroMovimentoEstoque>([this] { return new FrameCadastroMovimentoEstoque(this, sessao.database); });
}

void FramePrincipal::OnContasPagar(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroContaPagar>([this] { return new FrameCadastroContaPagar(this, sessao.database); });
}

void FramePrincipal::OnContasReceber(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroContaReceber>([this] { return new FrameCadastroContaReceber(this, sessao.database); });
}

void FramePrincipal::OnPagarContas(wxCommandEvent& event)
{
    AbrirCadastro<FramePagarContas>([this] { return new FramePagarContas(this, sessao.database); });
}

void FramePrincipal::OnReceberContas(wxCommandEvent& event)
{
    AbrirCadastro<FrameReceberContas>([this] { return new FrameReceberContas(this, sessao.database); });
}

void FramePrincipal::OnConciliacao(wxCommandEvent& event)
{
    AbrirCadastro<FrameConciliacao>([this] { return new FrameConciliacao(this, sessao.database); });
}

void FramePrincipal::OnRegrasExtrato(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroExtratoClassificacao>([this] { return new FrameCadastroExtratoClassificacao(this, sessao.database); });
}

void FramePrincipal::OnFluxoCaixa(wxCommandEvent& event)
{
    AbrirCadastro<FrameFluxoCaixa>([this] { return new FrameFluxoCaixa(this, sessao.database); });
}

void FramePrincipal::OnPosicaoPessoa(wxCommandEvent& event)
{
    AbrirCadastro<FramePosicaoPessoa>([this] { return new FramePosicaoPessoa(this, sessao.database); });
}

void FramePrincipal::OnResultadoPlano(wxCommandEvent& event)
{
    AbrirCadastro<FrameResultadoPlano>([this] { return new FrameResultadoPlano(this, sessao.database); });
}

void FramePrincipal::OnExtratoContas(wxCommandEvent& event)
{
    AbrirCadastro<FrameExtratoConta>([this] { return new FrameExtratoConta(this, sessao.database); });
}

void FramePrincipal::OnLancamentosAvulsos(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroLancamentoAvulso>([this] { return new FrameCadastroLancamentoAvulso(this, sessao.database); });
}

void FramePrincipal::OnTransferenciasContas(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroTransferenciaConta>([this] { return new FrameCadastroTransferenciaConta(this, sessao.database); });
}

void FramePrincipal::OnNotasFiscais(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroNotaFiscal>([this] { return new FrameCadastroNotaFiscal(this, sessao.database); });
    const wxString id = event.GetString(); // da devolucao de compra, pelo Ver nota da tela dela
    if (id.empty()) {
        return;
    }
    for (wxWindow* janela : GetChildren()) {
        FrameCadastroNotaFiscal* notas = dynamic_cast<FrameCadastroNotaFiscal*>(janela);
        if (notas && !notas->IsBeingDeleted()) {
            notas->Mostrar(id);
            return;
        }
    }
}

void FramePrincipal::OnManifesto(wxCommandEvent& event)
{
    AbrirCadastro<FrameManifesto>([this] { return new FrameManifesto(this, sessao.database); });
}

void FramePrincipal::OnInutilizacao(wxCommandEvent& event)
{
    AbrirCadastro<FrameInutilizacao>([this] { return new FrameInutilizacao(this, sessao.database); });
}

void FramePrincipal::OnSaldoEstoque(wxCommandEvent& event)
{
    try {
        FramePesquisaSaldoEstoque(this, sessao.database).ShowModal();
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), L"Atenção", wxOK | wxICON_INFORMATION, this);
    }
}

void FramePrincipal::OnMarcas(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroMarca>([this] { return new FrameCadastroMarca(this, sessao.database); });
}

void FramePrincipal::OnUnidades(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroUnidade>([this] { return new FrameCadastroUnidade(this, sessao.database); });
}

void FramePrincipal::OnExit(wxCommandEvent& event)
{
    Close();
}

void FramePrincipal::OnFecharJanela(wxCloseEvent& event)
{
    // Fecha as outras janelas primeiro: a que tiver alteracoes pergunta antes.
    const wxWindowList janelas = GetChildren(); // copia, porque a lista muda ao fechar
    for (wxWindow* janela : janelas) {
        if (event.CanVeto() && janela->IsTopLevel() && !janela->IsBeingDeleted() && !janela->Close()) {
            event.Veto();
            return;
        }
    }
    event.Skip();
}

void FramePrincipal::OnCEST(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroCEST>([this] { return new FrameCadastroCEST(this, sessao.database); });
}

void FramePrincipal::OnIPI(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroIPI>([this] { return new FrameCadastroIPI(this, sessao.database); });
}

void FramePrincipal::OnPisCofins(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroPisCofins>([this] { return new FrameCadastroPisCofins(this, sessao.database); });
}

void FramePrincipal::OnBancos(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroBanco>([this] { return new FrameCadastroBanco(this, sessao.database); });
}

void FramePrincipal::OnCarteirasCobranca(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroCarteiraCobranca>([this] { return new FrameCadastroCarteiraCobranca(this, sessao.database); });
}

void FramePrincipal::OnCentrosCusto(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroCentroCusto>([this] { return new FrameCadastroCentroCusto(this, sessao.database); });
}

void FramePrincipal::OnContasCorrentes(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroContaCorrente>([this] { return new FrameCadastroContaCorrente(this, sessao.database); });
}

void FramePrincipal::OnFeriados(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroFeriado>([this] { return new FrameCadastroFeriado(this, sessao.database); });
}

void FramePrincipal::OnCondicoesPagamento(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroCondicaoPagamento>([this] { return new FrameCadastroCondicaoPagamento(this, sessao.database); });
}

void FramePrincipal::OnFormasPagamento(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroFormaPagamento>([this] { return new FrameCadastroFormaPagamento(this, sessao.database); });
}

void FramePrincipal::OnPlanoContas(wxCommandEvent& event)
{
    AbrirCadastro<FrameCadastroPlanoContas>([this] { return new FrameCadastroPlanoContas(this, sessao.database); });
}

void FramePrincipal::OnPovoarAleatorio(wxCommandEvent& event)
{
    if (wxMessageBox(L"O ERP vai incluir registros inventados em todas as tabelas, menos nas que já vêm com dados oficiais. "
            L"Serve só para testar: não use em um banco com dados de verdade.\n\nBanco: " + sessao.database->Descricao() +
            L"\n\nDeseja incluir?", L"Confirmação", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) {
        return;
    }
    try {
        wxString resumo;
        {
            wxBusyCursor ampulheta;
            resumo = ClassPovoar(*sessao.database).Povoar();
        }
        wxMessageBox(L"Pronto! Registros incluídos:\n\n" + resumo +
            L"\n\nAs senhas dos usuários novos são sorteadas. Para entrar com um deles, mude a senha em Cadastros > Usuários.\n\n"
            L"Agora que há mais usuários, o ERP mostra a tela de login ao abrir.",
            L"Povoar Aleatório", wxOK | wxICON_INFORMATION, this);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem() + L"\n\nO que já tinha sido incluído continua no banco.", "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FramePrincipal::OnConversorNFe(wxCommandEvent& event)
{
    AbrirCadastro<FrameConversorNFe>([this] { return new FrameConversorNFe(this); });
}

void FramePrincipal::OnTerminalSQL(wxCommandEvent& event)
{
    if (!sessao.database->Conectado()) {
        wxMessageBox(L"Não há conexão com o banco de dados.\n"
            L"Entre novamente em Arquivo > Trocar usuário ou conexão.", L"Atenção", wxOK | wxICON_WARNING, this);
        return;
    }
    FrameTerminalSQL* terminal_sql = new FrameTerminalSQL(this, sessao.database);
    terminal_sql->Show();
}

void FramePrincipal::OnConfigBanco(wxCommandEvent& event)
{
    FrameConfigBanco dialogo(this, *config);
    dialogo.ShowModal();
}

void FramePrincipal::OnAjuda(wxCommandEvent& event)
{
    try {
        AbrirManual(wxEmptyString);
    }
    catch (const ERPException& e) {
        wxMessageBox(e.Mensagem(), "Erro", wxOK | wxICON_ERROR, this);
    }
}

void FramePrincipal::OnAbout(wxCommandEvent& event)
{
    FrameSobre(this).ShowModal();
}
