#pragma once

#include "FrameBasico.h"
#include "ClassCadastro.h"
#include "FramePesquisa.h"
#include "PanelJson.h"
#include <wx/evtloop.h>
#include <functional>
#include <map>
#include <memory>

// Base dos cadastros, dividida em tres paineis:
// - m_panelTop: Novo, Editar, Localizar, Excluir e Fechar;
// - m_panelClient: formulario montado pelo PanelJson;
// - m_panelBottom: Gravar e Cancelar.
//
// Todo cadastro deriva dela, com o nome FrameCadastroX, e informa o layout: ela
// monta o formulario, cuida do modo e dos botoes, le e grava (ver ClassCadastro).
// Na derivada ficam a pesquisa do Localizar, em CriarPesquisa(), e o que for
// especifico daquele cadastro, como um campo com painel proprio, em AdicionarPainel().
class FrameCadastro : public FrameBasico<wxFrame>
{
public:
    using Json = PanelJson::Json;

    // Cadastro do layout "layouts/nome.json". Lanca ERPException se ele nao
    // existir ou nao estiver mapeado com o banco.
    FrameCadastro(wxWindow* parent, const wxString& layout, std::shared_ptr<ClassDatabase> database);

    // Sem banco, so para testar a tela com um JSON. Lanca ERPException se os
    // dados nao forem um objeto nem uma lista.
    FrameCadastro(wxWindow* parent, const wxString& titulo, const Json& dados, const Json& estrutura);

    // Mostra a tela, no registro com esta chave, se informada, e so volta quando a pessoa
    // fechar. Enquanto isso, as outras janelas ficam bloqueadas. Devolve a chave do registro
    // que estava na tela, ou vazio, e destroi a tela.
    wxString ShowModal(const wxString& chave);

    // O mesmo, mas para incluir um registro so: abre no Novo, e fecha ao gravar ou cancelar.
    wxString ShowModalNovo(void);

    // Um registro novo ja comeca com este valor no campo gravado nesta coluna, como o produto em um
    // lote incluido pelo campo de lote.
    void SetInicial(const ClassCadastro::Filtrado& inicial) { this->inicial = inicial; }

    // Um registro novo ja comeca com o que esta funcao puser nele, como o fornecedor de uma nota importada.
    void SetPreencher(std::function<void(Json&)> preencher) { this->preencher = std::move(preencher); }

protected:
    std::shared_ptr<ClassDatabase> Database(void) const { return database; }

    enum class Modo { Consulta, Novo, Edicao };

    Modo GetModo(void) const { return modo; }
    PanelJson* Formulario(void) const { return m_formulario; }
    ClassCadastro& Cadastro(void) { return *cadastro; } // nao no teste com um JSON

    // Registro como foi lido do banco, sem o que esta sendo digitado.
    const Json& Registro(void) const { return dados; }
    bool TemRegistro(void) const { return tem_registro; }

    // Painel que mostra "campo", da raiz do registro, no lugar do PanelJson.
    // Crie com PainelCliente() como pai. Termina chamando AoMudarModo().
    wxWindow* PainelCliente(void) const { return m_panelClient; }
    void AdicionarPainel(wxWindow* painel, const std::string& campo);

    // Botao a mais no painel de cima, antes do Fechar. So fica ligado na consulta, com um registro na
    // tela. Com "sem_registro", vale tambem sem ele, e fica depois do Localizar. A falha da funcao e
    // mostrada. Para desligar em mais algum caso, use AoMudarModo().
    wxButton* AdicionarBotao(const wxString& rotulo, const wxArtID& icone, std::function<void(void)> funcao, bool sem_registro = false);
    void Abrir(const wxString& chave); // le do banco e mostra este registro
    // Executa e mostra as falhas, oferecendo restaurar, abrir ou usar um registro que ja existe.
    void Tentar(const std::function<void(void)>& acao);
    // O mesmo que o botao Novo.
    void Incluir(void) { Iniciar(Modo::Novo); }
    // Le de novo no banco o registro da tela.
    void Recarregar(void) { Abrir(cadastro->Chave(dados)); }

    // ---- O que cada cadastro pode completar. Uma ERPException cancela a acao.

    // Registro lido do banco, antes de aparecer na tela.
    virtual void AoLer(Json& registro) {}
    // Registro novo, com os valores iniciais, antes de aparecer na tela.
    virtual void AoIniciar(Json& registro) {}
    // Registro lido de novo do banco, antes de liberar a edicao.
    virtual void AntesDeEditar(const Json& registro) {}
    // Mudou o modo ou o registro: hora de acertar o painel proprio.
    virtual void AoMudarModo(void) {}
    // Registro com o que foi digitado, para completar e conferir.
    virtual void AntesDeGravar(Json& registro) {}
    // Registro ja gravado, com a chave, ainda dentro da transacao: para gravar o que depende
    // dele. GetModo() e Registro() ainda sao os de antes.
    virtual void AoGravar(const Json& registro) {}
    // Antes de perguntar se quer mesmo excluir.
    virtual void AntesDeExcluir(const Json& registro) {}
    virtual wxString PerguntaExcluir(const Json& registro) const;
    // Registro que acabou de ser excluido, como estava, ainda dentro da transacao.
    virtual void AoExcluir(const Json& registro) {}
    // Registro excluido, como estava, antes de voltar.
    virtual void AntesDeRestaurar(const Json& registro) {}

    // Janela do botao Localizar.
    virtual std::unique_ptr<FramePesquisa> CriarPesquisa(void) { return nullptr; }

    // Pesquisa do cadastro de origem, em um que herda de outro (ver "herda" em ClassEstrutura).
    virtual std::unique_ptr<FramePesquisa> CriarPesquisaOrigem(void) { return nullptr; }

    // Esc cancela o que esta sendo digitado ou, na consulta, fecha a tela.
    wxButton* BotaoEsc(void) const override { return modo == Modo::Consulta ? m_btnFechar : m_btnCancelar; }

    // Informam falha por ERPException. Quando Gravar() termina sem erro, a tela
    // volta para o modo de consulta.
    virtual void Localizar(void);
    virtual void Excluir(void);
    virtual void Gravar(void);

private:
    Modo modo = Modo::Consulta;
    std::shared_ptr<ClassDatabase> database;
    std::unique_ptr<ClassCadastro> cadastro; // nulo no teste com um JSON
    Json estrutura;
    Json dados; // registro mostrado, para o Cancelar desfazer a edicao
    bool tem_registro;
    std::string campo_do_painel;
    ClassCadastro::Filtrado inicial;
    std::function<void(Json&)> preencher;
    std::vector<std::pair<wxButton*, bool>> botoes; // de AdicionarBotao(), e se vale sem registro
    wxGUIEventLoop* laco = nullptr; // so em ShowModal()
    bool so_um = false; // em ShowModalNovo()
    wxWindow* m_painelExtra = nullptr;
    wxPanel* m_panelTop;
    wxPanel* m_panelClient;
    wxPanel* m_panelBottom;
    PanelJson* m_formulario = nullptr;
    wxButton* m_btnNovo;
    wxButton* m_btnEditar;
    wxButton* m_btnLocalizar;
    wxButton* m_btnExcluir;
    wxButton* m_btnFechar;
    wxButton* m_btnOrigem = nullptr; // so se o cadastro herda de outro
    wxButton* m_btnGravar;
    wxButton* m_btnCancelar;

    FrameCadastro(wxWindow* parent, std::shared_ptr<ClassDatabase> database, std::unique_ptr<ClassCadastro> cadastro);
    void CriarTela(void);
    // Passa a mostrar este registro, em modo de consulta.
    void SetDados(const Json& dados, bool tem_registro);
    PanelJson::FuncoesLookup FuncoesLookup(void);
    // O "filtro" do lookup, com o valor que esta na tela. Lanca ERPException se ainda nao houver.
    ClassCadastro::Filtrado FiltroDoLookup(const Json& no);
    // Um registro que existe, mas fica fora do filtro, precisa dizer isso: para a pessoa, ele so "nao existe". Lanca
    // ERPException se o registro com esta chave, ou todos, se ela for vazia, estiverem fora.
    void ConferirFiltro(const Json& no, const ClassCadastro::Filtrado& filtro, const wxString& chave) const;
    Json ProcurarLookup(const Json& no, const std::string& campo, const wxString& codigo);
    bool PesquisarLookup(wxWindow* janela, const Json& no, const wxString& texto, bool mostrar, Json& valor);
    bool CadastrarLookup(wxWindow* janela, const Json& no, Json& valor);
    void MontarFormulario(const Json& dados);
    // Os dois trocam varios controles: quem os chama em seguida trava o desenho da janela
    // com wxWindowUpdateLocker, para tudo mudar de uma vez, sem piscar.
    void SetModo(Modo modo);
    // Botoes Novo e Editar: antes, busca no banco o que pode ter mudado.
    void Iniciar(Modo modo);
    void AtualizarOpcoes(void);
    // Desfaz a exclusao e mostra o registro.
    void Restaurar(const wxString& chave);
    void Executar(void (FrameCadastro::* acao)(void));
    bool Perguntar(const CampoException& e, const wxString& titulo, const wxString& pergunta);

    // ---- Cadastro que herda de outro: aproveita, em um novo, o registro de origem.
    std::map<std::string, Json> conferidos; // ultimo valor de cada campo que ja foi procurado
    void BuscarOrigem(void);
    void UsarOrigem(const wxString& chave);
    void ConferirDigitado(const Json::json_pointer& campo); // ao sair de um campo
    void OnFecharJanela(wxCloseEvent& event);
};
