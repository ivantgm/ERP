#pragma once

#include "ClassException.h"
#include "ConfigBanco.h"
#include <wx/string.h>
#include <set>
#include <vector>

// Resultado de um comando SQL, igual para qualquer banco.
struct DataSet
{
    struct Coluna
    {
        wxString nome;
        bool numerica = false;
        wxString titulo; // para mostrar; vazio = nome
    };

    std::vector<Coluna> colunas;
    std::vector<std::vector<wxString>> linhas;
    long long linhas_afetadas = 0;

    // false quando o comando nao devolve colunas (insert, update, create...)
    bool TemResultado(void) const { return !colunas.empty(); }
};

struct TabelaInfo
{
    struct Campo
    {
        wxString nome;
        wxString tipo;
        bool operator==(const Campo& o) const { return nome == o.nome && tipo == o.tipo; }
    };

    wxString nome;
    std::vector<Campo> campos;
    bool operator==(const TabelaInfo& o) const { return nome == o.nome && campos == o.campos; }
};

// Classe base dos bancos de dados. O restante do programa so conhece esta
// classe; para suportar outro banco, crie uma derivada e inclua o tipo em
// ClassDatabaseFactory. As falhas sao informadas por DatabaseException.
class ClassDatabase
{
public:
    virtual ~ClassDatabase(void) = default;

    virtual void Conectar(void) = 0;
    virtual void Desconectar(void) = 0;
    virtual bool Conectado(void) const = 0;

    // Executa um ou mais comandos separados por ";". Devolve o
    // resultado do ultimo.
    virtual DataSet Execute(const wxString& sql) = 0;

    // Id gerado pelo ultimo INSERT desta conexao.
    long long UltimoId(void);

    // Devolve o texto entre aspas simples, pronto para entrar em um comando SQL.
    virtual wxString Escapar(const wxString& texto) const = 0;

    // Devolve o nome de uma tabela ou coluna, pronto para entrar em um comando SQL.
    virtual wxString EscaparNome(const wxString& nome) const;

    // Expressao SQL que deixa um texto em minusculas, tambem nas letras com
    // acento. Comparadas assim, "a" e "A" sao iguais, mas "a" com e sem acento nao.
    virtual wxString SqlMinusculas(const wxString& expressao) const = 0;

    // Expressao SQL para procurar e ordenar um valor, de qualquer tipo, sem diferenciar
    // maiusculas nem acentos. O texto procurado passa antes por SemAcentos().
    virtual wxString SqlSemAcentos(const wxString& expressao) const = 0;

    // Expressao SQL com a parte inteira de um numero que nao seja negativo.
    virtual wxString SqlInteiro(const wxString& expressao) const = 0;

    // Expressao SQL com a data e a hora locais.
    virtual wxString SqlAgora(void) const = 0;

    // Quem entrou no ERP por esta conexao, para registrar exclusoes e edicoes.
    // 0 se ninguem entrou.
    long long Usuario(void) const { return usuario; }
    void SetUsuario(long long id) { usuario = id; }

    // Id da conexao no config.db, preenchido pela ClassDatabaseFactory. 0 se ela
    // ainda nao foi gravada.
    long long Conexao(void) const { return conexao; }
    void SetConexao(long long id) { conexao = id; }

    virtual TipoBanco Tipo(void) const = 0;

    // Copia o banco inteiro para um arquivo novo e devolve o caminho. Devolve
    // vazio se o banco nao permite isso e o backup tem de ser feito a parte.
    virtual wxString FazerCopia(void) { return wxEmptyString; }

    // Texto curto para mostrar ao usuario qual banco esta em uso.
    virtual wxString Descricao(void) const = 0;

    // Use a classe Transacao.
    virtual wxString SqlIniciarTransacao(void) const = 0;

    std::vector<TabelaInfo> GetEstrutura(void);
    bool TemColuna(const wxString& tabela, const wxString& coluna);

protected:
    // Consulta que devolve tabela, campo e tipo, ordenada por tabela e posicao.
    virtual wxString SqlEstrutura(void) const = 0;
    virtual wxString SqlUltimoId(void) const = 0;

private:
    long long usuario = 0;
    long long conexao = 0;
    std::set<wxString> colunas; // "tabela.coluna", da ultima leitura: no MySQL, ler a estrutura a cada cadastro demora
};

// Varios comandos que valem juntos: sem Confirmar(), como quando ha uma exception, o
// banco volta a ficar como estava. Nao pode haver uma dentro de outra.
class Transacao
{
public:
    explicit Transacao(ClassDatabase& database);
    ~Transacao(void);
    Transacao(const Transacao&) = delete;
    Transacao& operator=(const Transacao&) = delete;

    void Confirmar(void);

private:
    ClassDatabase& database;
    bool confirmada = false;
};
