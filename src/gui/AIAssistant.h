#pragma once

#include <QWidget>
#include <QTextEdit>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QSettings>
#include <QLabel>
#include <QComboBox>

class EditorInterface;

/**
 * AI Assistant widget for generating OpenSCAD code using OpenAI API.
 *
 * This widget provides a chat-like interface where users can describe
 * 3D models in natural language and receive generated OpenSCAD code.
 */
class AIAssistant : public QWidget
{
  Q_OBJECT

public:
  explicit AIAssistant(QWidget *parent = nullptr);
  ~AIAssistant() override;

  void setEditor(EditorInterface *editor);

  // Settings
  void setApiKey(const QString& apiKey);
  QString getApiKey() const;
  void setModel(const QString& model);
  QString getModel() const;

signals:
  void codeGenerated(const QString& code);
  void insertCodeRequested(const QString& code);

public slots:
  void sendMessage();
  void clearChat();
  void applySettings();

private slots:
  void onNetworkReply(QNetworkReply *reply);
  void onSendButtonClicked();
  void onInsertCodeClicked();
  void onCopyCodeClicked();

private:
  void setupUI();
  void addMessage(const QString& message, bool isUser);
  void addCodeBlock(const QString& code);
  void setLoading(bool loading);
  QString extractCodeFromResponse(const QString& response);
  void saveSettings();
  void loadSettings();
  QString buildSystemPrompt() const;

  // UI Components
  QTextEdit *chatHistory;
  QLineEdit *inputField;
  QPushButton *sendButton;
  QPushButton *clearButton;
  QPushButton *insertCodeButton;
  QPushButton *copyCodeButton;
  QLabel *statusLabel;
  QComboBox *modelSelector;

  // Network
  QNetworkAccessManager *networkManager;

  // State
  EditorInterface *activeEditor;
  QString lastGeneratedCode;
  QString apiKey;
  QString currentModel;
  bool isLoading;

  // Chat history for context
  QStringList conversationHistory;

  static const QString OPENAI_API_URL;
  static const QString DEFAULT_MODEL;
};
