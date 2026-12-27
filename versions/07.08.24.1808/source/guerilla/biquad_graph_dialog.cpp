/* ---------- headers */

#include "stdafx.h"
#include "guerilla/biquad_graph_dialog.h"
#include "guerilla/tag_information.h"
#include "math/real_math.h"
#include "toolbox/dsp_filter_helpers.h"

/* ---------- constants */

enum
{
	k_frequency_response_length = 256,

	k_minimum_frequency = 100,
	k_maximum_frequency = 20000,
	k_default_frequency = 4500,

	k_minimum_q = 10, // hundredths
	k_maximum_q = 3000,
	k_default_q = 100
};

// the program has them as numbers in its code, not as variables
#define k_sample_rate 48000.0
#define k_q_scale 100.0
#define k_minimum_response 0.000588f

/* ---------- message map */

#undef THIS_FILE
static char THIS_FILE[] = ".\\biquad_graph_dialog.cpp";

#define new match_debug_new(13)
IMPLEMENT_DYNCREATE(c_biquad_graph_dialog, field_dialog)
#undef new

BEGIN_MESSAGE_MAP(c_biquad_graph_dialog, field_dialog)
	ON_WM_HSCROLL()
	ON_WM_PAINT()
	ON_CBN_SELCHANGE(IDC_BIQUAD_FILTER_TYPE, SetModifiedFlag)
END_MESSAGE_MAP()

/* ---------- code */

void c_biquad_graph_dialog::OnHScroll(UINT code, UINT position, CScrollBar* scroll_bar)
{
	if (scroll_bar->GetDlgCtrlID() == IDC_BIQUAD_FREQUENCY_SLIDER || scroll_bar->GetDlgCtrlID() == IDC_SOUND_SCALE_SLIDER)
	{
		UpdateData(TRUE);
	}
	else
	{
		field_dialog::OnHScroll(code, position, scroll_bar);
	}
}

void c_biquad_graph_dialog::draw_graph(CDC* dc)
{
	dc->BitBlt(m_graph_rect.left, m_graph_rect.top, m_graph_rect.Width(), m_graph_rect.Height(), m_graph_dc.get(), 0, 0, SRCCOPY);
}

c_biquad_graph_dialog::c_biquad_graph_dialog()
{
}

void c_biquad_graph_dialog::OnPaint()
{
	CPaintDC dc(this);

	draw_graph(&dc);
	field_dialog::OnPaint();
}

void c_biquad_graph_dialog::update_graph()
{
	s_biquad_filter biquad_filter;
	real frequency = (real)m_frequency_slider.GetPos();
	real frequency_response[k_frequency_response_length];

	calculate_biquad_filter(&biquad_filter, (e_iir_filter_type)PIN(m_filter_type.GetCurSel(), 0, k_number_of_iir_filter_types - 1), frequency / k_sample_rate, m_q_slider.GetPos() / k_q_scale);
	calculate_biquad_frequency_response_spectrum(&biquad_filter, frequency_response, k_frequency_response_length);

	m_graph_dc->BitBlt(0, 0, m_graph_rect.Width(), m_graph_rect.Height(), NULL, 0, 0, BLACKNESS);

	{
		CPen thin_pen(PS_SOLID, 1, RGB(255, 255, 255));
		CPen* old_pen = NULL;

		old_pen = m_graph_dc->SelectObject(&thin_pen);

		real bottom_db = -64.0f;
		real top_db = 20.0f;
		real zero_db = normalize_and_clamp_linear(top_db, bottom_db, 0.0f, true);

		m_graph_dc->MoveTo(0, (int)(m_graph_rect.Height() * zero_db));
		m_graph_dc->LineTo(m_graph_rect.Width(), (int)(m_graph_rect.Height() * zero_db));

		real db_response = 20.0f * log10f(MAX(frequency_response[0], k_minimum_response));

		match_assert(".\\biquad_graph_dialog.cpp", 155, db_response>=-100.0f);

		m_graph_dc->MoveTo((int)(m_graph_rect.Width() * normalize_and_clamp_linear(0.0f, 24000.0f, frequency, true)), 0);
		m_graph_dc->LineTo((int)(m_graph_rect.Width() * normalize_and_clamp_linear(0.0f, 24000.0f, frequency, true)), m_graph_rect.Height());

		m_graph_dc->MoveTo(0, (int)(m_graph_rect.Height() * normalize_and_clamp_linear(top_db, bottom_db, db_response, true)));

		for (long response_index = 1; response_index < NUMBEROF(frequency_response); response_index++)
		{
			real l_db_response = 20.0f * log10f(MAX(frequency_response[response_index], k_minimum_response));

			match_assert(".\\biquad_graph_dialog.cpp", 180, l_db_response>=-100.0f);

			m_graph_dc->LineTo(
				(int)(m_graph_rect.Width() * normalize_and_clamp_linear(0.0f, (real)k_frequency_response_length, (real)response_index, true)),
				(int)(m_graph_rect.Height() * normalize_and_clamp_linear(top_db, bottom_db, l_db_response, true)));
		}

		m_graph_dc->SelectObject(old_pen);
	}

	CClientDC dc(this);

	draw_graph(&dc);
}

void c_biquad_graph_dialog::DoDataExchange(CDataExchange* data_exchange)
{
	CDialog::DoDataExchange(data_exchange);
	DDX_Control(data_exchange, IDC_BIQUAD_FREQUENCY_SLIDER, m_frequency_slider);
	DDX_Control(data_exchange, IDC_SOUND_SCALE_SLIDER, m_q_slider);
	DDX_Control(data_exchange, IDC_BIQUAD_FILTER_TYPE, m_filter_type);

	BOOL save_and_validate = data_exchange->m_bSaveAndValidate;
	data_exchange->m_bSaveAndValidate = FALSE;

	float freq = (float)m_frequency_slider.GetPos();
	float q_value = m_q_slider.GetPos() / k_q_scale;

	DDX_Text(data_exchange, IDC_BIQUAD_FREQUENCY_TEXT, freq);
	DDX_Text(data_exchange, IDC_REAL_UPPER_BOUND, q_value);

	data_exchange->m_bSaveAndValidate = save_and_validate;

	if (m_graph_dc.get())
	{
		update_graph();
	}
}

int c_biquad_graph_dialog::create(CWnd* parent, field_information* field_info)
{
	int result = field_dialog::create(parent, IDD, field_info, _field_custom);

	if (result)
	{
		UpdateData(FALSE);
		m_frequency_slider.SetRange(k_minimum_frequency, k_maximum_frequency);
		m_frequency_slider.SetPos(k_default_frequency);
		m_q_slider.SetRange(k_minimum_q, k_maximum_q);
		m_q_slider.SetPos(k_default_q);
		UpdateData(FALSE);

		GetDlgItem(IDC_BIQUAD_GRAPH)->GetWindowRect(&m_graph_rect);
		ScreenToClient(&m_graph_rect);

		{
			CClientDC dc(this);

			m_graph_dc.reset(match_debug_new(89) c_function_dc(&dc, m_graph_rect.Size(), CSize(0, 0)));
		}

		update_graph();
	}

	return result;
}
