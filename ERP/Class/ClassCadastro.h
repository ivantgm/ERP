#pragma once

#include "ClassDatabase.h"
#include "ClassEstrutura.h"
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

// Um dos campos da ordenacao de ClassCadastro::Pesquisar().
struct OrdemCampo
{
    wxString coluna; // no banco
    bool decrescente = false;
};

// Le e grava os registros de um cadastro conforme o layout dele: dois arquivos
// da pasta "layouts", ao lado do executavel. "nome.json" tem os campos, com
// valores de exemplo, e "nome.struct.json" diz como mostrar e onde gravar cada
// um (ver ClassEstrutura). O banco ja precisa estar atualizado.
//
// Um cadastro tem a tabela dele, com campos simples, objetos na propria tabela,
// objetos ou listas em blob e lookups, e as tabelas das listas ("gravar": "tabela"),
// cada uma ligada a chave do registro, que e a da origem se ele herda de outro. Lista dentro de lista ainda nao. Tudo e gravado em uma
// transacao, e so as linhas que mudaram. Falhas: ERPException.
//
// Nenhuma mascara vai para o banco (ver ClassMascara).
//
// Toda tabela tem os campos de controle, que nao entram no layout:
// - u_delete e ts_delete: quem excluiu e quando. Excluir() so preenche os dois, e
//   dai em diante o registro nao aparece mais, ate Restaurar() apagar;
// - u_insert e ts_insert: quem incluiu e quando. Vazios nos registros de antes deles.
// - u_edit e ts_edit: quem alterou por ultimo e quando. Incluir nao preenche.
class ClassCadastro
{
public:
    using Json = ClassEstrutura::Json;

    ClassCadastro(const wxString& layout, ClassDatabase& database);

    wxString Titulo(void) const;
    const Json& Estrutura(void) const { return estrutura->Raiz(); }

    // ---- Cadastro que herda de outro (ver "herda" em ClassEstrutura). O registro tem os
    // campos do cadastro de origem e os proprios, e a chave e a da origem. Gravar muda
    // os dois; excluir so tira deste cadastro, e o registro de origem fica.
    bool Herda(void) const { return derivada.has_value(); }
    const wxString& TituloOrigem(void) const { return titulo_origem; }
    std::vector<Json::json_pointer> CamposProprios(void) const;
    std::vector<Json::json_pointer> ListasProprias(void) const;
    // Registro de origem, mesmo excluido, com os campos proprios vazios. Incluir() com ele
    // aproveita o registro que ja existe, e o restaura se preciso.
    Json LerOrigem(const wxString& chave) const;
    // Lanca ExistenteException ou ExcluidoException se ele ja tem este cadastro.
    void ConferirOrigem(const wxString& chave);
    // Procura o valor deste campo, se for um unico da origem, nos registros que ja
    // existem. Alem das excecoes acima, lanca ExistenteException se um deles pode ser usado.
    void ConferirCampo(const Json& registro, const Json::json_pointer& campo);

    // Caminho da chave no registro. Depois de gravada, ela nao muda.
    const Json::json_pointer& CampoChave(void) const { return principal.colunas[0].campo; }

    // Registro novo: os campos do layout, sem os valores de exemplo.
    const Json& Vazio(void) const { return vazio; }

    // O mesmo, ja com os "valor_inicial" da estrutura.
    Json Novo(void) const;
    // Item novo de uma lista, com todos os campos vazios.
    Json NovoItem(const Json::json_pointer& lista) const;

    // Valor de um campo lookup que aponta para este registro. "no" e o campo na
    // estrutura. Traz tambem um registro excluido.
    Json LerLookup(const Json& no, const wxString& chave) const;

    // So os registros com este valor na coluna, em uma pesquisa ou em um lookup (ver "filtro" em
    // ClassEstrutura). Coluna vazia quer dizer todos.
    struct Filtrado
    {
        wxString coluna;
        wxString valor;
        wxString operador; // vazio = "=". Pode ser ">=", "<=", "<", ">", ou "IS NULL" e "IS NOT NULL", sem o valor. Em "IN",
                           // o valor e uma lista ou um SELECT, montado pelo programa e ja com Escapar()
    };
    void Filtrar(const Filtrado& filtrado) { filtrados = { filtrado }; } // vale para Pesquisar() e TemRegistros()
    void Filtrar(const std::vector<Filtrado>& filtrados) { this->filtrados = filtrados; } // so os que atendem a todos
    // Poe o valor no campo que e gravado nesta coluna da tabela principal. Em um lookup, le o registro.
    void PorColuna(Json& registro, const Filtrado& valor) const;

    // Registro com este valor em um campo do lookup. Lanca ERPException se nao houver, ou se
    // estiver excluido.
    Json ProcurarLookup(const Json& no, const std::string& campo, const wxString& valor, const Filtrado& filtrado = {}) const;
    static wxString ChaveLookup(const Json& no, const Json& valor); // vazio se nao houver registro

    // Conteudo, em hexadecimal, de um campo do tipo imagem, que no registro e so o endereco dele
    // (ver ArquivoBanco). Ao gravar, o endereco mantem o que esta no banco.
    wxString LerArquivo(const wxString& endereco) const;

    // Valores para os campos do objeto "no", da estrutura, pela "busca" do campo dele (ver
    // ClassEstrutura). Objeto vazio se nao houver registro com este valor.
    Json Buscar(const Json& no, const std::string& campo, const wxString& valor) const;

    // Le de novo as opcoes que vem de tabelas, para a proxima Estrutura().
    void AtualizarOpcoes(void) { estrutura->CarregarOpcoes(database); }

    // Procura no banco os registros que tem todas as palavras do texto, cada uma em
    // qualquer coluna, sem diferenciar maiusculas nem acentos. Devolve uma pagina, de
    // ate "quantidade" linhas depois de pular "pular", com a chave e os campos simples
    // como aparecem na tela, menos senha. Primeiro vem o que tem esta chave, depois os
    // que comecam com o texto; a chave desempata, para nenhum se repetir nem faltar
    // entre as paginas. Texto vazio traz todos, tambem em paginas: as telas
    // nunca carregam a tabela inteira de uma vez.
    // "ordem" troca a ordem acima por estes campos, na prioridade em que estao, como
    // aparecem na tela e sem diferenciar maiusculas nem acentos. Coluna que nao existe
    // mais e ignorada.
    // Campos de listas e de lookups entram com "na_pesquisa" (ver ClassEstrutura).
    // Se a estrutura tem a "ordem" na raiz, vale sempre ela, e nao a pedida.
    DataSet Pesquisar(const wxString& texto, int pular, int quantidade, const std::vector<OrdemCampo>& ordem = {});
    bool OrdemFixa(void) const { return !ordem_fixa.empty(); }
    std::vector<DataSet::Coluna> Colunas(void) const; // nome e titulo das de Pesquisar()

    Json Ler(const wxString& chave);
    // Excluir nao deixa se o registro estiver em um cadastro que herda deste.
    // Conferem os campos requeridos e unicos, e lancam CampoException se algum
    // falhar. Se o valor for de um registro excluido, e uma ExcluidoException.
    // Devolvem o registro como ficou no banco, ja com a chave gerada por ele.
    // "ao_gravar" recebe esse registro ainda dentro da transacao: uma exception dele desfaz tudo.
    using FuncaoAoGravar = std::function<void(const Json&)>;
    Json Incluir(const Json& registro, const FuncaoAoGravar& ao_gravar = nullptr);
    // "lido" e o registro como estava quando a pessoa comecou a editar: nas listas, so muda o
    // que ela mudou, e um item incluido no banco enquanto isso continua la.
    Json Alterar(const Json& registro, const Json& lido = Json(), const FuncaoAoGravar& ao_gravar = nullptr);
    void Excluir(const Json& registro, const FuncaoAoGravar& ao_excluir = nullptr); // "ao_excluir" e como o "ao_gravar"

    struct Excluido
    {
        wxString chave;
        wxString aviso; // qual e o registro, quem excluiu e quando
    };
    // Registro excluido que tem este texto em um campo unico.
    std::optional<Excluido> ProcurarExcluido(const wxString& texto);
    bool TemRegistros(void); // conta tambem os excluidos
    Json LerExcluido(const wxString& chave);
    // Volta com os dados que tinha. Lanca CampoException se outro registro ja usa
    // o valor de um campo unico dele.
    Json Restaurar(const wxString& chave);

    // Texto da chave de um registro; vazio se ele for novo.
    wxString Chave(const Json& registro) const;
    // Chave e segundo campo, como em: 3 - Administradores.
    wxString Descricao(const Json& registro) const;

private:
    struct Lookup;
    struct Coluna
    {
        Json::json_pointer campo; // caminho do campo no registro, ou no item da lista
        wxString nome;            // coluna no banco
        wxString caption;
        std::string tipo;
        bool requerido;
        bool unico;
        const Json* no;           // atributos na estrutura
        Json modelo;              // valor do layout, para saber o tipo no JSON; null se nao tiver
        std::shared_ptr<const Lookup> lookup; // so no campo que aponta para outra tabela
    };
    struct Lookup
    {
        wxString tabela;
        wxString chave;                 // coluna
        Json::json_pointer campo_chave; // dentro do objeto
        std::vector<Coluna> colunas;
    };
    struct Tabela
    {
        wxString nome;
        Json vazio;                  // registro ou item novo
        std::vector<Coluna> colunas; // a primeira e a chave
        bool auto_incremento = false;
        // So nas listas:
        Json::json_pointer lista; // no registro
        wxString ligacao;         // coluna com a chave do registro dono
        std::string padrao;       // campo_padrao
        bool propria = false;     // do cadastro que herda, e nao do de origem
    };
    struct ColunaPesquisa
    {
        Coluna coluna; // nome e o que a coluna tem no resultado
        wxString sql;  // de onde vem o valor
    };

    ClassDatabase& database;
    std::unique_ptr<ClassEstrutura> estrutura;
    wxString layout;
    Json exemplo;
    Json vazio;
    Tabela principal; // a de origem, se este cadastro herda de outro
    std::optional<Tabela> derivada; // com os campos proprios; a "chave" e a coluna que aponta para a origem
    wxString titulo_origem;
    std::vector<Tabela> listas;
    std::vector<ColunaPesquisa> pesquisa; // a primeira e a chave
    std::vector<OrdemCampo> ordem_fixa;   // da pesquisa
    std::vector<Filtrado> filtrados;      // da pesquisa

    wxString SqlFiltrado(const std::vector<Filtrado>& filtrados, const wxString& apelido) const; // vazio ou " AND ..."
    static wxString Arquivo(const wxString& layout);
    Json Herdar(Json gravada); // junta o layout de origem com este
    bool Proprio(int indice) const; // campo da tabela derivada
    // Tabela em que o registro e incluido e excluido.
    const Tabela& Propria(void) const { return derivada ? *derivada : principal; }
    void LerColunas(void);
    Json::json_pointer Caminho(int indice, int dono) const; // do campo, a partir do dono dele
    Tabela CriarLista(int indice) const;
    static Coluna CriarColuna(const Json& no, const Json::json_pointer& campo, const Json& modelo);
    static std::shared_ptr<const Lookup> CriarLookup(const Json& no);
    void LerColunasPesquisa(void);
    void LerOrdemFixa(void);
    static wxString Caption(const Coluna& coluna, const wxString& valor); // como aparece na lista
    static std::vector<std::pair<wxString, long long>> Flags(const Coluna& coluna);
    wxString SqlOrdem(const Coluna& coluna) const; // expressao para ordenar por ela
    wxString Contem(const Coluna& coluna, const wxString& palavra) const;
    void ConferirControle(const Tabela& tabela) const;
    wxString Filtro(const Tabela& tabela, const wxString& chave, bool excluido = false) const;
    Json Ler(const wxString& chave, bool excluido);
    Json LerRegistro(const wxString& chave, const wxString& filtro, const wxString& aviso) const;
    std::vector<Json> LerLinhas(const Tabela& tabela, const wxString& filtro) const;
    Json LerLookup(const Lookup& lookup, const wxString& chave) const;
    // O campo de um lookup na consulta: a coluna ou, se ele vier de uma terceira tabela, o que buscar nela.
    wxString SqlDoLookup(const Coluna& coluna, const wxString& apelido) const;
    wxString Inserir(const Tabela& tabela, const Json& registro, const wxString& dono = wxEmptyString); // devolve a chave
    // Grava se algo mudou em relacao ao que esta no banco.
    void Atualizar(const Tabela& tabela, const Json& antes, const Json& registro);
    void ExcluirLinha(const Tabela& tabela, const wxString& chave);
    void GravarLista(const Tabela& lista, const wxString& dono, const Json& antes, const Json& lido, Json itens);
    // O valor que vai para a coluna: em um lookup, a chave dentro do objeto.
    static const Json& Valor(const Coluna& coluna, const Json& registro);
    static bool Vazio(const Coluna& coluna, const Json& registro);
    wxString SqlEdicao(void) const; // u_edit e ts_edit, para o UPDATE
    wxString SqlUsuario(void) const;
    void Conferir(const Json& registro, bool novo);
    void ConferirUnico(const Tabela& tabela, const Coluna& coluna, const Json& registro, bool novo);
    void ConferirHerdeiros(const wxString& chave) const;
    struct Repetido
    {
        wxString chave;
        wxString excluido_por; // vazio se nao foi excluido
        wxString excluido_em;
    };
    // Outro registro com o valor, menos o da chave informada. Prefere um nao excluido.
    std::optional<Repetido> ProcurarRepetido(const Tabela& tabela, const Coluna& coluna, const Json& valor, const wxString& chave);
    std::optional<Repetido> Situacao(const Tabela& tabela, const wxString& chave) const;
    static std::optional<Repetido> LerRepetido(const DataSet& dados);
    void Restaurar(const Tabela& tabela, const wxString& chave);
    wxString AvisoExcluido(const Repetido& repetido);
    wxString Exclusao(const Repetido& repetido) const; // quem e quando
    wxString ParaSql(const Coluna& coluna, const Json& valor) const;
    Json DoBanco(const Coluna& coluna, const wxString& texto) const;
};
