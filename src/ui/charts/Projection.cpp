#include "Projection.h"
#include <QVector4D>

QPointF chart::Projection::toPixel(double index, double price) const noexcept
{
	const QVector4D clip = m_mvpMatrix * QVector4D(static_cast<float>(index), static_cast<float>(price), 0.0f, 1.0f);
	return { (1.0 + clip.x()) * m_width / 2.0, (1.0 - clip.y()) * m_height / 2.0 };
}
