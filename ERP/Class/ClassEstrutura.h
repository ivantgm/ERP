#pragma once

#include "ClassDatabase.h"
#include <wx/arrstr.h>
#include <wx/string.h>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

// Estrutura de um JSON de dados: diz como mostrar e editar cada campo. Fica em
// outro arquivo, ao lado: "pessoa.json" tem a estrutura em "pessoa.struct.json".
//
// Ela acompanha os niveis dos dados e descreve cada campo uma vez, nao por item:
//
// {
//     "versao": 1, "caption": "Pessoa", "tipo": "objeto",
//     "banco": { "tabela": "pessoa" },
//     "campos": {
//         "id":     { "caption": "Codigo", "tipo": "inteiro", "chave_primaria": true,
//                     "auto_incremento": true, "banco": { "coluna": "id" } },
//         "cpf":    { "caption": "CPF", "tipo": "texto", "editavel": true,
//                     "mascara": "999.999.999-99", "tamanho_minimo": 14, "tamanho_maximo": 14,
//                     "banco": { "coluna": "cpf" } },
//         "acesso": { "caption": "Acesso", "tipo": "flags", "editavel": true, "flags": [ "Ler", "Gravar" ] },
//         "estado": { "caption": "Estado", "tipo": "lista_fechada", "editavel": true,
//                     "opcoes": [ { "valor": "SP", "caption": "Sao Paulo" } ] },
//         "filhos": { "caption": "Filhos", "tipo": "lista", "campos": { ... } },
//         "notas":  { "caption": "Notas", "tipo": "lista", "item": { "tipo": "inteiro", ... } }
//     }
// }
//
// - tipo: texto, cpf-cnpj, senha, arquivo, imagem, inteiro, decimal, data, sim_nao, flags,
//   lista_aberta, lista_fechada, objeto ou lista;
// - senha nao aparece na tela e a ClassCadastro grava so o hash dela, que nunca
//   volta para o registro. Ao alterar, vazia mantem a que ja estava gravada, e null apaga;
// - recuperavel, so para senha: em vez do hash, grava com Cifrar(), para o programa poder
//   usar depois, como a de um certificado. Tambem nunca volta para o registro;
// - arquivo: o conteudo de um arquivo, em um blob. No registro fica em hexadecimal, e a
//   tela so mostra o tamanho. "extensoes" e a lista das que podem ser escolhidas, como
//   [ "pfx", "p12" ], e tamanho_maximo, em bytes, vale 1 MB se nao for informado;
// - imagem: um arquivo que aparece em miniatura, com a tabela da lista e na tela do item. O
//   conteudo so e lido do banco na hora de mostrar (ver ArquivoBanco), e a imagem grande e
//   reduzida ao escolher (ver ClassImagem);
// - lista_fechada so aceita as "opcoes", e vazio se nao for requerido;
//   lista_aberta tambem aceita outro texto;
// - "opcoes_tabela" busca as opcoes no banco, no lugar das "opcoes" digitadas:
//   { "tabela": "uf", "valor": "sigla", "exibir": "nome" };
//   Com "flags" e "bit", so oferece os registros que tem este bit marcado na coluna
//   de flags: { ..., "flags": "cadastro", "bit": "4" } e o quarto item dela. O que
//   ficar de fora so aparece se ja for o valor do campo, como um excluido;
// - flags e um inteiro de 32 bits: cada item de "flags" e um bit, na ordem, a
//   partir do menor. Item vazio e um bit sem uso;
// - "campos" descreve um objeto ou os objetos de uma lista; "item", os outros
//   valores de uma lista;
// - mascara, so para texto: 9 e um digito, A uma letra e * qualquer caractere. O
//   valor precisa estar completo. "mascaras" e uma lista delas: vale a que tem a
//   quantidade de caracteres do texto e, se nenhuma servir, ele fica sem formatar.
//   A mascara so existe na tela, e nao e gravada no banco (ver ClassMascara), a nao ser
//   com "gravar_mascara": true;
// - cpf-cnpj: um texto com a mascara do CPF ou do CNPJ, conforme a quantidade de
//   caracteres. Nao grava se os dois ultimos numeros nao conferirem;
// - precisao, so para decimal: quantas casas o operador ve. Nao limita o que ele
//   digita nem o que e gravado. Sem ela, aparecem todas;
// - caixa, so para texto: "upper" ou "lower" troca as letras ao digitar. Sem ela
//   (AnyCase), ficam como foram digitadas;
// - requerido: nao pode ficar vazio. O tamanho minimo so vale para o que foi
//   preenchido, menos o minimo 1, que tambem obriga a preencher;
// - unico: nao se repete na tabela, sem diferenciar maiusculas. Vazio pode. Quem
//   confere e a ClassCadastro, com um select; nao use UNIQUE no banco;
// - chave_primaria: uma so por tabela, sem chave composta. A regra do sistema e
//   toda tabela ter a coluna id, chave e auto incremento, entao o campo "id" ja
//   vem com os dois. Dispensa requerido e unico;
// - auto_incremento, so na chave: quem gera o valor e o banco, e ninguem digita;
// - hint: ajuda mostrada com F1 no campo. Pode ter varias linhas. Vale para
//   qualquer um: sem o do campo, F1 mostra o da lista ou do objeto em que ele
//   esta e, por ultimo, o da raiz;
// - ajuda: id da secao do manual (manual/manual.xml) que o botao Mais ajuda do F1
//   abre. Procura na mesma ordem do hint e, sem nenhuma, usa a da tela;
// - oculto: o campo existe no JSON e e gravado, mas nao aparece na tela;
// - rotulo: o texto em cima do campo no formulario, quando ele precisa dizer mais que o
//   caption, que continua nas tabelas e nas mensagens;
// - campo_padrao, so em uma lista de objetos: o campo sim_nao que diz qual item e o
//   padrao. Enquanto a lista tiver itens, um deles, e so um, esta marcado;
// - ordem, em uma lista: a tabela dela aparece sempre nesta ordem, sem mudar a dos dados:
//   [ { "campo": "data", "decrescente": true }, { "campo": "id", "decrescente": true } ].
//   Item novo, ainda sem a chave, conta como o de maior chave. Na raiz, e a ordem da
//   pesquisa do cadastro. Onde ela existe, nao ha o botao Ordenar;
// - posicao, em uma lista: o campo inteiro que guarda a ordem dos itens, como em
//   "posicao": "posicao". A tabela ganha os botoes Subir e Descer, e o programa numera de 1 em
//   diante. O campo deve ser o primeiro da "ordem" e nao ser editavel;
// - soma, em um campo inteiro ou decimal do item de uma lista: a soma da coluna aparece
//   embaixo da tabela;
// - acumular, em uma lista: poe na tabela, logo a direita do campo, uma coluna calculada com
//   o saldo dele ate cada linha. So existe na tela:
//   [ { "campo": "valor", "caption": "Saldo", "decrescente": true } ].
//   Acumula de cima para baixo ou, com decrescente, de baixo para cima, para a lista em que
//   o mais novo fica em cima. Sem caption, o titulo e Acumulado;
// - valor_inicial: o valor do campo em um registro ou item novo, como "L" ou true. Em uma
//   data, "hoje" e a data do dia;
// - na_pesquisa, em um campo do item dessa lista, ou de um lookup: aparece como
//   coluna na pesquisa do cadastro. Em uma lista, vale o do item padrao. Os campos
//   simples do cadastro sempre aparecem, a nao ser com na_pesquisa false;
// - nova_linha: o campo comeca outra linha no formulario;
// - largura: quanto o campo ocupa da linha no formulario, em caracteres; cabem 96 em cada uma.
//   Sem ela, depende do tipo e do tamanho maximo. Em um campo de um lookup, ver abaixo;
// - linhas, so para texto: altura do campo, para um texto longo;
// - busca, em um campo de texto: ao sair dele, ou no Enter, preenche outros campos do
//   mesmo objeto com um registro de uma tabela, se houver:
//   { "tabela": "cep", "coluna": "cep", "preenche": { "rua": "rua", "municipio": "id_municipio" } }
//   Em "preenche", cada campo e a coluna de onde ele vem; em um lookup, e a da chave. O que
//   estiver vazio na tabela nao muda o campo. So procura quando o valor muda;
// - lookup, em um campo de um lookup: ele aparece em um edit proprio, na ordem em que esta em
//   "campos", e o valor diz para que serve: "chave" procura exatamente o que foi digitado (o
//   campo precisa ser unico na outra tabela), "pesquisa" procura parte do texto e "leitura" so
//   mostra. Os sem ele nao aparecem. Se nenhum tiver, vale a chave da tabela, o primeiro dos outros
//   e a pesquisa, e o resto e leitura;
// - largura, no mesmo campo: tamanho do edit, em caracteres. Sem ela, o da chave e o da
//   mascara, ou 10, e os outros ocupam o espaco que sobrar;
// - na_tabela false, no mesmo campo: fica fora do texto do lookup nas tabelas dos itens. Em um campo
//   do item de uma lista, a tabela dela nao tem a coluna dele;
// - filtro, em um lookup: so oferece os registros da outra tabela em que esta coluna tem o mesmo
//   valor de outro lookup do cadastro, que precisa ser preenchido antes, como os lotes do produto:
//   "filtro": { "campo": "produto", "coluna": "id_produto" }. O registro novo, no F2, ja vem com
//   ele. So vale para os campos da raiz do cadastro;
// - visivel_se, em um campo simples ou lookup: so aparece conforme o valor de outros, que precisam vir
//   antes dele no layout: { "cst": [ "00", "10" ], "calculo": [ "P" ] } pede os dois. Uma lista de
//   objetos assim pede um deles: [ { "cst": [ "10" ] }, { "csosn": [ "201" ] } ]. O nome e o de um
//   campo do mesmo objeto, o de dentro de um lookup ("classe.codigo") ou, com barra, o caminho a
//   partir do comeco do formulario ("/regime"). O valor aceita * e ?: "?*" e qualquer um preenchido.
//   O campo que nao aparece nao e conferido e e gravado vazio. So vale nas telas: o
//   "requerido" dele, em um campo que nao vai em um blob, a ClassCadastro exigiria sempre;
// - editavel false, em uma lista: sem os botoes que mudam os itens, que so podem ser vistos;
// - nfe: o campo da NF-e que este preenche, pelo caminho no catalogo (ver ClassSchemaNFe), como
//   "ide/natOp". Pode ser uma lista deles, e * vale por um nivel: "det/imposto/ICMS/*/vBC";
// - requerido_nfe: a nota exige este campo. E conferido ao emitir, e nao ao gravar;
// - herda, so na raiz: o cadastro tem todos os campos de outro layout e mais os dele, em
//   uma tabela ligada a daquele: { "layout": "pessoa", "coluna": "id_pessoa" }. Os
//   arquivos deste layout so tem os campos proprios. Quem junta e a ClassCadastro;
// - o que nao esta em uso nao aparece no arquivo.
//
// "banco" diz onde gravar, e e opcional:
// - raiz: tabela. A chave e o campo com chave_primaria;
// - campo simples: coluna;
// - lista: gravar = "tabela", com tabela e ligacao (coluna que guarda a chave do
//   registro dono da lista), ou gravar = "blob", com coluna. Se nenhum campo dela
//   for a chave primaria, tem tambem chave (coluna que identifica o item);
// - objeto: sem "gravar", os campos dele sao colunas da mesma tabela;
//   gravar = "lookup": coluna guarda a chave de outra tabela, com tabela, chave
//   e exibir (coluna mostrada na pesquisa); gravar = "blob", com coluna. Os campos
//   do lookup sao colunas da outra tabela, um deles a chave; na tela aparecem
//   juntos, em um campo so, e nunca sao gravados nela. Um deles pode vir de uma terceira
//   tabela, e nao pode ser chave, como a sigla da unidade no lookup do produto:
//   { "coluna": "id_unidade", "tabela": "unidade", "chave": "id", "exibir": "sigla" }.
//
// Os tipos antigos "opcoes" e "flag" sao lidos como lista_fechada e sim_nao, e
// "numero", como inteiro ou decimal, conforme os dados. A chave que ficava na raiz
// passa para o campo.
//
// Atributos desconhecidos sao mantidos, para o formato poder crescer.
class ClassEstrutura
{
public:
    using Json = nlohmann::ordered_json;

    static const int MAXIMO_PRECISAO = 15; // casas decimais mostradas

    struct Campo
    {
        wxString caminho;              // ex.: "endereco.rua" ou "filhos[].nome"
        Json* no;                      // atributos do campo, dentro da estrutura
        wxString exemplo;              // primeiro valor encontrado nos dados
        std::vector<wxString> valores; // valores diferentes encontrados
        bool nos_dados = false;        // false: so existe na estrutura gravada
        int pai = -1;                  // indice do campo em que este fica
        std::string chave;             // nome no JSON

        std::string Tipo(void) const { return no->value("tipo", ""); }
        bool Simples(void) const { return Tipo() != "objeto" && Tipo() != "lista"; }
        bool EhArquivo(void) const { return Tipo() == "arquivo" || Tipo() == "imagem"; }
        bool TemOpcoes(void) const { return Tipo() == "lista_aberta" || Tipo() == "lista_fechada"; }
    };

    // Completa a estrutura gravada com os campos que faltam. Para comecar do
    // zero, passe nullptr. Lanca ERPException se a gravada for invalida.
    ClassEstrutura(const Json& dados, const Json& gravada, const wxString& caption);
    ClassEstrutura(const ClassEstrutura&) = delete;
    ClassEstrutura& operator=(const ClassEstrutura&) = delete;

    // Nome do arquivo de estrutura de um arquivo de dados.
    static wxString Arquivo(const wxString& arquivo_dados);
    static bool EhArquivoEstrutura(const wxString& arquivo);

    // Estrutura gravada para o arquivo de dados, ou null se ele nao tiver uma.
    static Json Ler(const wxString& arquivo_dados);

    std::vector<Campo>& Campos(void) { return campos; }

    const Json& Raiz(void) const { return raiz; }

    void SetTexto(int indice, const char* atributo, const wxString& valor); // "hint" ou "ajuda"; vazio tira

    // ---- Opcoes que vem de uma tabela: atributos tabela, valor e exibir.

    wxString TabelaOpcoes(int indice, const std::string& atributo) const;
    void SetTabelaOpcoes(int indice, const std::string& atributo, const wxString& valor);
    // Registro excluido vem com "excluido": true, para mostrar o que ja esta
    // gravado; ele nao e oferecido como opcao nova.
    // Le do banco as opcoes de todos os campos que usam uma tabela, para montar
    // o formulario. Se alguma falhar, le as outras e so depois lanca ERPException.
    void CarregarOpcoes(ClassDatabase& database);

    // ---- Chave primaria, uma por tabela.

    // Campo que e a chave da tabela; "dono" e 0, para a raiz, ou o indice de uma
    // lista. -1 se nenhum for.
    int CampoChave(int dono) const;
    // Campo simples que e coluna da tabela da raiz ou de uma lista.
    bool PodeSerChave(int indice) const;
    // Marcar um campo desmarca o outro da mesma tabela. Se for inteiro, ja fica
    // como auto incremento.
    void SetChave(int indice, bool chave);

    // ---- Campos de um lookup: o que cada um e na tela.

    // "chave", "pesquisa", "leitura" ou vazio, se nao aparece. Vale tambem para a estrutura
    // que nao diz nada (ver o atributo lookup, no alto).
    static std::string UsoNoLookup(const Json& no_lookup, const std::string& campo);
    static bool EhChaveDoLookup(const Json& no_lookup, const Json& no_campo);
    bool EhCampoDeLookup(int indice) const;
    std::string UsoNoLookup(int indice) const;
    void SetUsoNoLookup(int indice, const std::string& uso);
    // Troca a ordem com o campo de cima (-1) ou de baixo (1), do mesmo lookup.
    bool PodeMover(int indice, int passo) const;
    void Mover(int indice, int passo);

    // ---- Mapeamento com o banco. O indice e a posicao em Campos().

    wxString Banco(int indice, const std::string& atributo) const;
    void SetBanco(int indice, const std::string& atributo, const wxString& valor);
    // Os atributos que este campo precisa ter, conforme o tipo e "gravar".
    std::vector<std::string> AtributosBanco(int indice) const;
    // false se ele ja vai junto em um blob, ou se a lista dele nao e gravada.
    bool PodeMapear(int indice) const;
    // Tabela em que fica a coluna deste campo.
    wxString TabelaDoCampo(int indice) const;
    // Completa as colunas vazias pelo nome do campo. Se a tabela estiver na
    // lista, so usa colunas que existem nela. Devolve quantas preencheu.
    int PreencherColunas(const std::vector<TabelaInfo>& tabelas);
    // O que falta, ou se repete, em um mapeamento ja iniciado.
    wxArrayString PendenciasBanco(void) const;

    // Campo acima deste que define a tabela: a raiz (0), uma lista ou um lookup.
    int DonoDaTabela(int indice) const;

    // Deixa um so item marcado neste campo (ver campo_padrao): o "preferido", se
    // informado, ou o primeiro marcado ou, sem nenhum, o primeiro da lista.
    static bool EhPadrao(const Json& item, const std::string& campo);
    static void AcertarPadrao(Json& lista, const std::string& campo, int preferido = -1);

    // O atributo "ordem" de uma lista ou da raiz. Lanca ERPException se for invalido.
    struct Ordem
    {
        std::string campo;
        bool decrescente;
    };
    static std::vector<Ordem> LerOrdem(const Json& no);

    // O atributo "acumular" de uma lista. Lanca ERPException se for invalido.
    struct Acumular
    {
        std::string campo;
        wxString caption;
        bool decrescente;
    };
    static std::vector<Acumular> LerAcumular(const Json& no);

    // Poe em um registro ou item novo os "valor_inicial" dos campos deste no.
    static void PorValoresIniciais(const Json& no, Json& registro);

    // Confere os campos e devolve a estrutura pronta para gravar.
    const Json& Concluir(void);

private:
    using Amostras = std::vector<const Json*>;

    Json raiz;
    std::vector<Campo> campos; // na ordem dos dados; o primeiro e a raiz

    void Completar(Json& no, const Amostras& amostras, const wxString& caption);
    void CompletarCampos(Json& no, const Amostras& objetos);
    void Listar(Json& no, const Amostras& amostras, const wxString& caminho, const wxString& prefixo,
        int pai, const std::string& chave);
    // Incluir um atributo em um no com filhos muda os filhos de endereco:
    // refaz Campo::no, na mesma ordem de Listar().
    void Religar(Json& no, size_t& indice);
    void AcertarChaves(void);
};
