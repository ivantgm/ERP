#pragma once

#include "ClassEmissorNFe.h"
#include <map>
#include <vector>

// As notas que outros emitiram para a empresa, no Ambiente Nacional: a distribuicao de DF-e, que as entrega, e a
// manifestacao do destinatario, que diz o que ele acha de cada uma.
//
// A tabela manifesto tem uma linha por nota. Ela comeca so com o resumo e, depois da ciencia ou de outra manifestacao, a
// Sefaz libera o XML completo, que fica na coluna xml, byte por byte como veio: a entrada de compras parte dele (ver
// LerXML()). Quem e so transportador, ou esta autorizado a ver a nota, ja recebe a completa e nao se manifesta.
//
// Cada documento da distribuicao tem um numero, o NSU, e precisa ser pedido na sequencia. O ultimo lido fica em
// manifesto_nsu, gravado junto com os documentos: se a conexao cair, a proxima busca continua dali. Sem mais nada para
// entregar, a Sefaz exige uma hora de intervalo, e bloqueia por outra quem insiste. O ERP nem deixa pedir antes disso.
//
// Cada manifestacao e uma linha de manifesto_evento, gravada antes do envio com o cstat vazio. Se ficar sem resposta, a
// proxima tentativa envia de novo o mesmo XML, e a duplicidade tambem quer dizer que ela foi registrada.
class ClassManifesto
{
public:
    // tpEvento
    static constexpr const char* CONFIRMACAO = "210200";
    static constexpr const char* CIENCIA = "210210";
    static constexpr const char* DESCONHECIMENTO = "210220";
    static constexpr const char* NAO_REALIZADA = "210240"; // a unica com justificativa

    static constexpr size_t MINIMO = 15, MAXIMO = 255; // letras da justificativa

    ClassManifesto(ClassDatabase& database, const ClassSefaz::Executor& executor = nullptr) : database(database), executor(executor) {}

    struct Empresa
    {
        wxString id; // empresa.id_pessoa
        wxString nome;
    };
    static std::vector<Empresa> Empresas(ClassDatabase& database);
    static wxString Nome(const wxString& tipo); // "Ciência da operação"

    struct Resultado
    {
        bool ok = false; // tudo o que foi pedido deu certo
        wxString mensagem; // para mostrar
    };

    // Busca na Sefaz tudo o que ha de novo para a empresa. Lanca ERPException se nao der nem para pedir.
    Resultado Distribuir(const wxString& empresa);
    // "notas" sao da tabela manifesto. Registrada a manifestacao, ja baixa o XML que faltar. As que nao puderem ser
    // manifestadas ficam na mensagem, e as outras seguem.
    Resultado Manifestar(const std::vector<wxString>& notas, const wxString& tipo, const wxString& justificativa = wxString());
    // Baixa o XML completo pela chave. A Sefaz aceita 20 pedidos por hora, e o normal e ele vir na distribuicao.
    Resultado Baixar(const std::vector<wxString>& notas);

    struct Consulta
    {
        wxString ultima;   // data e hora; vazia se nunca buscou
        wxString liberada; // so se ainda nao chegou
        wxString nsu;
    };
    static Consulta UltimaConsulta(ClassDatabase& database, const wxString& empresa);

    // O XML completo, para a entrada de compras. Lanca ERPException se ele ainda nao foi baixado.
    static ClassEmissorNFe::Arquivo LerXML(ClassDatabase& database, const wxString& nota);

    struct DaCompra // a nota de uma entrada de compra, como esta na Sefaz
    {
        wxString id; // na tabela manifesto; vazio se a distribuicao nao a trouxe
        wxString nome; // "NF-e 123 de Fornecedor"
        wxString manifestacao;
        bool confirmavel = false; // autorizada, para esta empresa e ainda sem a confirmacao
        wxString prazo; // ultimo dia para se manifestar, em ISO. Vazio se nao der para saber
        bool cancelada = false;
        wxString cancelada_em; // em ISO. Vazio se nao der para saber
        wxString Aviso(void) const; // so se foi cancelada
    };
    static DaCompra LerDaCompra(ClassDatabase& database, const wxString& compra);
    // A justificativa que ficou sem resposta ou foi recusada, para nao ter que digitar de novo.
    static wxString UltimaJustificativa(ClassDatabase& database, const wxString& nota);

private:
    ClassDatabase& database;
    ClassSefaz::Executor executor;

    struct Conexao // com a Sefaz, em nome de uma empresa
    {
        ClassSefaz sefaz;
        wxString empresa;
        wxString documento; // CNPJ ou CPF
        wxString Filtro(void) const; // as linhas dela
    };
    Conexao Conectar(const wxString& empresa) const;
    // Uma por empresa, para nao abrir o certificado a cada nota.
    Conexao& Conectar(const wxString& empresa, std::map<wxString, Conexao>& abertas) const;

    struct Nota // da tabela manifesto
    {
        wxString id, empresa, chave, papel, situacao, manifestacao, numero;
        bool tem_xml = false;
        wxString Nome(void) const { return "NF-e " + numero; }
    };
    Nota Ler(const wxString& id) const;

    // ---- O que a distribuicao entrega
    struct Documento
    {
        std::string xml;
        long long nsu = 0;
    };
    struct Contagem
    {
        int novas = 0, completas = 0, canceladas = 0, eventos = 0, ignorados = 0;
        std::vector<wxString> compras; // as que usaram uma nota agora cancelada
        wxString Texto(void) const;
        wxString Aviso(void) const; // das compras
    };
    struct NotaLida;
    struct EventoLido;
    static std::vector<Documento> Abrir(const std::string& resposta, Contagem& contagem);
    static bool Entender(const Documento& documento, const wxString& empresa, NotaLida& nota, EventoLido& evento);
    void Guardar(const Conexao& conexao, const std::vector<Documento>& documentos, Contagem& contagem); // dentro de uma Transacao
    void Guardar(const Conexao& conexao, const Documento& documento, const NotaLida& nota, Contagem& contagem);
    void Guardar(const Conexao& conexao, const Documento& documento, const EventoLido& evento, Contagem& contagem);

    void AvisarCompra(const Conexao& conexao, const wxString& chave, Contagem& contagem) const; // a nota foi cancelada

    struct Controle // de manifesto_nsu
    {
        wxString id, liberada;
        long long ultimo = 0, maior = 0;
    };
    Controle AbrirControle(const Conexao& conexao);
    void Bloquear(const Conexao& conexao); // a Sefaz avisou que so atende daqui a uma hora

    // ---- Manifestacao e download de uma nota
    struct Passo
    {
        wxString falha;     // vazia se deu certo
        wxString feito;
        bool parar = false; // as outras tambem falhariam
    };
    Passo Enviar(Conexao& conexao, const Nota& nota, const wxString& tipo, const wxString& justificativa);
    Passo Registrada(const Nota& nota, const wxString& tipo, const wxString& evento, const std::string& pedido, const ClassSefaz::Resposta& resposta);
    std::string Montar(const Conexao& conexao, const Nota& nota, const wxString& tipo, int sequencia, const wxString& justificativa) const;
    Passo BaixarUma(Conexao& conexao, const Nota& nota);
    int PedidosNaHora(const Conexao& conexao) const; // de download pela chave
    static Resultado Resumir(const std::vector<Passo>& passos, size_t total, const wxString& varias);

    wxDateTime Agora(void) const; // no relogio do banco
    wxString Usuario(void) const;
};
