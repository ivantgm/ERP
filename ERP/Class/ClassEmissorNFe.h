#pragma once

#include "ClassCadastro.h"
#include "ClassSefaz.h"
#include <string>

// Emissao da NF-e: numera, monta, assina, confere com o schema, envia e trata a resposta.
//
// A situacao da nota passa por R ou J (pode ser mudada), E (enviada, sem resposta definitiva) e A (autorizada):
// - tudo ate a assinatura fica em uma transacao: se algo falhar, a nota nao muda e nenhum numero e gasto;
// - o XML assinado e gravado antes do envio, em nota_fiscal_xml. Se a conexao cair, a nota fica em E, e a proxima
//   tentativa consulta a chave antes: a Sefaz pode ter autorizado e so a resposta ter se perdido;
// - rejeitada, volta a poder ser mudada, e usa o mesmo numero na proxima vez.
class ClassEmissorNFe
{
public:
    ClassEmissorNFe(ClassDatabase& database, const ClassSefaz::Executor& executor = nullptr) : database(database), executor(executor) {}

    struct Resultado
    {
        bool autorizada = false;
        wxString mensagem; // para mostrar
    };
    // Emite um rascunho ou uma rejeitada. Em uma enviada sem resposta, consulta e, se a Sefaz nao tiver, envia de
    // novo. Lanca ERPException se nao der nem para enviar.
    Resultado Emitir(const wxString& nota);

    struct Arquivo
    {
        wxString nome; // sugerido, com a chave
        std::string xml;
    };
    // O XML da nota: o que vai para o cliente, com o protocolo, ou o assinado, se ainda nao foi autorizada. Lanca
    // ERPException se nao houver.
    static Arquivo LerXML(ClassDatabase& database, const wxString& nota);

    // ---- Tambem para os eventos (ver ClassEventoNFe)

    // Poe a assinatura: "info", o infNFe ou o infEvento, e ela ficam dentro de um elemento com este nome.
    static std::string Assinar(const std::string& nome, const std::string& atributos, const std::string& info, const ClassCertificado& certificado);
    // Uma linha para a nota ("evento" vazio) e uma para cada evento: o que tem o protocolo toma o lugar do que foi enviado.
    static void GravarXML(ClassDatabase& database, const wxString& nota, const wxString& evento, const std::string& xml);
    static wxString Edicao(const ClassDatabase& database); // u_edit e ts_edit, para um update

private:
    ClassDatabase& database;
    ClassSefaz::Executor executor;

    struct Dados // da nota, no banco
    {
        wxString id, situacao, empresa, modelo, chave, serie, numero, ambiente;
        wxString Nome(void) const { return "NF-e " + numero; }
    };
    Dados Ler(const wxString& nota) const;
    void Numerar(Dados& dados, const ClassSefaz& sefaz);
    std::string Preparar(Dados& dados, const ClassSefaz& sefaz); // devolve a NFe
    Resultado Enviar(const Dados& dados, ClassSefaz& sefaz, const std::string& nfe);
    Resultado Consultar(const Dados& dados, ClassSefaz& sefaz, const std::string& nfe, bool reenviar);
    Resultado Autorizada(const Dados& dados, const std::string& nfe, const std::string& protocolo);
    // "sem_numero": o numero ja e de outra nota na Sefaz, e a proxima tentativa pega outro.
    Resultado Rejeitada(const Dados& dados, const ClassSefaz::Resposta& resposta, bool sem_numero);
    void Mudar(const Dados& dados, const wxString& situacao, const ClassSefaz::Resposta& resposta, const wxString& mais = wxString());
};
