#pragma once

#include "ClassEmissorNFe.h"

// Os eventos da nota autorizada que o emitente registra na Sefaz: o cancelamento e, so na NF-e, a carta de correcao.
//
// Cada um e uma linha de nota_fiscal_evento, com o XML dele em nota_fiscal_xml. Os dois sao gravados antes do envio, com
// o cstat vazio: se a conexao cair, ele continua assim, e a proxima tentativa consulta a nota antes. Registrado, recebe o
// protocolo. Rejeitado, fica no historico com o motivo, e a sequencia dele serve para o proximo.
//
// O cancelamento da NFC-e que tem outra no lugar, emitida em contingencia, e o por substituicao, com 7 dias de prazo em vez
// de 30 minutos. O da NF-e e sempre o comum.
class ClassEventoNFe
{
public:
    enum class Tipo { Cancelamento, Correcao };

    ClassEventoNFe(ClassDatabase& database, const ClassSefaz::Executor& executor = nullptr) : database(database), executor(executor) {}

    struct Resultado
    {
        bool registrado = false;
        wxString mensagem; // para mostrar
    };
    // "texto" e a justificativa ou a correcao. Lanca ERPException se nao der nem para enviar.
    Resultado Enviar(const wxString& nota, Tipo tipo, const wxString& texto);

    static size_t Minimo(void) { return 15; } // letras do texto
    static size_t Maximo(Tipo tipo) { return tipo == Tipo::Cancelamento ? 255 : 1000; }

    // O ultimo texto enviado, registrado ou nao: a carta de correcao nova substitui as anteriores, e precisa repetir o que
    // elas corrigiram. Vazio se nao houver.
    static wxString UltimoTexto(ClassDatabase& database, const wxString& nota, Tipo tipo);

    // O XML do ultimo registrado, com o protocolo. Vazio se nao houver.
    static ClassEmissorNFe::Arquivo LerXML(ClassDatabase& database, const wxString& nota, Tipo tipo);

private:
    ClassDatabase& database;
    ClassSefaz::Executor executor;

    struct Dados // da nota, no banco
    {
        wxString id, situacao, empresa, chave, protocolo, numero, modelo;
        wxString substituta; // a chave da que ficou no lugar dela, se ja autorizada
        const char* Codigo(Tipo tipo) const; // o tpEvento
        wxString Nome(void) const { return (modelo == "65" ? "NFC-e " : "NF-e ") + numero; }
    };
    Dados Ler(const wxString& nota) const;
    Resultado Pedir(const wxString& nota, Tipo tipo, const wxString& digitado);
    std::string Montar(const Dados& dados, const ClassSefaz& sefaz, Tipo tipo, int sequencia, const wxString& texto) const; // assinado
    wxString Inserir(const Dados& dados, const wxString& tipo, const wxString& sequencia, const wxString& texto, const std::string& xml);
    // Poe o protocolo. Dentro de uma Transacao de quem chama, porque muda mais de uma tabela.
    void Registrar(const Dados& dados, const wxString& evento, const std::string& pedido, const std::string& retorno);
    // Poe no historico o que a Sefaz tem, e tira o que nao chegou nela. Devolve false se ela nao respondeu.
    bool Conferir(const Dados& dados, ClassSefaz& sefaz, wxString& resposta);
    Resultado Concluido(const Dados& dados, Tipo tipo) const;
    Resultado JaCancelada(const Dados& dados, Tipo tipo) const;
    void Excluir(const wxString& filtro);
};
