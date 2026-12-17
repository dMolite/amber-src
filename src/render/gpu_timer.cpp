/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    gpu_timer.cpp
 * Purpose: Timer queries in a ring, read only once the card has finished.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "render/gpu_timer.hpp"

#include "render/gl/gl_loader.hpp"

#include <utility>

namespace amber
{

namespace
{

constexpr double NANOSECONDS_PER_MILLISECOND = 1.0e6;

} // namespace

CGpuTimer::CGpuTimer(std::string strName) : m_strName(std::move(strName))
{
}

void CGpuTimer::Begin()
{
    if (m_aQueries[0].Get() == 0)
    {
        std::array<GLuint, QUERY_COUNT> aNames{};
        gl::CreateQueries(GL_TIME_ELAPSED, static_cast<GLsizei>(QUERY_COUNT), aNames.data());
        const std::string strLabel = m_strName + " time";
        for (std::size_t i = 0; i < QUERY_COUNT; ++i)
        {
            m_aQueries[i] = CGlName<&DeleteGlQuery>(aNames[i]);
            gl::Label(GL_QUERY, aNames[i], strLabel.c_str());
        }
    }
    if (m_uPending == QUERY_COUNT)
    {
        return;
    }
    gl::BeginQuery(GL_TIME_ELAPSED, m_aQueries[(m_uOldest + m_uPending) % QUERY_COUNT].Get());
    m_bRunning = true;
}

void CGpuTimer::End()
{
    if (!m_bRunning)
    {
        return;
    }
    gl::EndQuery(GL_TIME_ELAPSED);
    ++m_uPending;
    m_bRunning = false;
}

bool CGpuTimer::TakeResult(double& dMilliseconds)
{
    if (m_uPending == 0)
    {
        return false;
    }
    const GLuint uQuery = m_aQueries[m_uOldest].Get();
    GLint iAvailable = GL_FALSE;
    gl::GetQueryObjectiv(uQuery, GL_QUERY_RESULT_AVAILABLE, &iAvailable);
    if (iAvailable == GL_FALSE)
    {
        return false;
    }
    GLuint64 uNanoseconds = 0;
    gl::GetQueryObjectui64v(uQuery, GL_QUERY_RESULT, &uNanoseconds);
    m_uOldest = (m_uOldest + 1) % QUERY_COUNT;
    --m_uPending;
    dMilliseconds = static_cast<double>(uNanoseconds) / NANOSECONDS_PER_MILLISECOND;
    return true;
}

} // namespace amber
