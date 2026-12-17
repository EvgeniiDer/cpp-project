#pragma once
#include <QOpenGLWidget>
#include <QOpenGlFunctions>
#include <vector>
#include <memory>
#include <atomic>
#include "ChartTypes.h" 
#include"../../core/network/common/NetworkTypes.h"
#include<QPointer>

class CandleLayer;
class GridLayer;
class AxisLayer;
class CrosshairLayer;
class SweepLayer;
class IChartLayer;
class LinkManager;
class MarketDataManager;

struct Candle;
struct MarketEvent;


class FastChart : public QOpenGLWidget, protected QOpenGLFunctions
{
	Q_OBJECT
public:
	explicit FastChart(QWidget* parent = nullptr);
	~FastChart() override;
	CandleLayer* getCandleLayer()const
	{
		return m_candleLayer;
	}
	void loadData(const std::vector<Candle>& dat);
	void setContext(MarketDataManager* manager, const QString& exchangeName, const QString& symbol, const QString& marketType);
	void switchInterval(const ChartInterval& newInterval);

		//switch symbol
	void switchSymbol(const QString& exchangeName, const QString& symbol, const QString& marketType);
	void setChartId(int);
public slots:
	void onDeepHistoryReceived(int chartId, const QString& exchangeName, const QString& symbol, const std::vector<Candle>& candles);
	void onLiveCandleReceived(const QString& exchangeName, const QString& symbol,const ChartInterval& interval, const Candle& liveCandle);
protected:
	void initializeGL() override;
	void paintGL() override;
	void resizeGL(int w, int h) override;

	void wheelEvent(QWheelEvent* event) override;
	void mousePressEvent(QMouseEvent* event) override;
	void mouseMoveEvent(QMouseEvent* event) override;
	void mouseReleaseEvent(QMouseEvent* event) override;
	void mouseDoubleClickEvent(QMouseEvent* event) override;

	void enterEvent(QEnterEvent* event) override;
	void leaveEvent(QEvent* event) override;


private:
#ifdef QT_DEBUG
	chart::CameraStat m_lastLoggedCam;
	size_t m_lastLoggedCount = 0;
#endif

	int m_chartId = 0;
	void autoScaleY();
	chart::DragState getZoneAt(const QPointF& pos);
	chart::DragState m_dragState = chart::DragState::None;
	QMatrix4x4 calculateMvpMatrix();
	void loadSweepHistory();
	void onMarketEventDetected(const MarketInstrument& instrument, const MarketEvent& event);

	chart::ChartSettings m_settings;
	chart::CameraStat m_cam;
	QPointF m_mousePixelPos;
	bool m_isMouseInside = false;

	QPointF m_lastMousePos;
	bool m_isDragging = false;

	std::vector<std::unique_ptr<IChartLayer>> m_layers;
	
	std::atomic<bool> m_isInitialized{ false };
	std::atomic<bool> m_isLocked{ false };


	//LAYERS!!! 
	CandleLayer* m_candleLayer = nullptr;
	SweepLayer* m_sweepLayer = nullptr;
	GridLayer* m_gridLayer = nullptr;
	AxisLayer* m_axisLayer = nullptr;
	CrosshairLayer* m_crosshairLayer = nullptr;

	QPointer<MarketDataManager> m_dataManager;
	QString m_exchangeName;
	QString m_symbol;
	QString m_marketType;
	bool m_isHistoryLoaded = false;
	bool m_isLoadingHistory = false;
	//ChangeInterval
	ChartInterval m_currentInterval;
};



