sh101::Controls controls() const
	{
		auto s = [this](int i) { return double(get(i)) / 10.0; };
		sh101::Controls c;
		c.lfoRate = s(P_lfo_rate);
		c.lfoWave = sh101::LfoWave(getInt(P_lfo_wave));
		c.vcoMod = s(P_vco_mod);
		c.pulseWidth = s(P_pulse_width);
		c.pwmSource = sh101::PwmSource(getInt(P_pwm_source));
		c.pulseLevel = s(P_pulse_level);
		c.sawLevel = s(P_saw_level);
		c.subLevel = s(P_sub_level);
		c.noiseLevel = s(P_noise_level);
		c.subMode = sh101::SubMode(getInt(P_sub_mode));
		c.vcfFreq = s(P_vcf_freq);
		c.vcfRes = s(P_vcf_res);
		c.vcfEnv = s(P_vcf_env);
		c.vcfMod = s(P_vcf_mod);
		c.vcfKybd = s(P_vcf_kybd);
		c.vcaMode = sh101::VcaMode(getInt(P_vca_mode));
		c.attack = s(P_attack);
		c.decay = s(P_decay);
		c.sustain = s(P_sustain);
		c.release = s(P_release);
		c.trigger = sh101::Trigger(getInt(P_env_trigger));
		c.volume = s(P_volume);
		c.tune = 0.5 + double(get(P_tune)) / 10.0;
		c.portamento = s(P_portamento);
		c.portaMode = sh101::PortaMode(getInt(P_porta_mode));
		c.bendVco = s(P_bend_vco);
		c.bendVcf = s(P_bend_vcf);
		c.lfoModDepth = s(P_bend_lfo);
		// The mods: overdrive 1x..8x, the LFO's C9 switched (LfoScale).
		if (getInt(P_mods) == 0)
			return c; // PURE: the stock board
		auto &m = c.mods;
		// Each mod is off at zero (DRIVE, AMOUNT, LEVEL at 0, PWM SOURCE at OFF); CIRCUIT's PURE turns them all off. The
		// *_on switches of the first layout are no longer read.
		m.drive = 1.0 + 7.0 * s(P_drive);
		m.pwmSource = sh101::ModPwmSource(getInt(P_pwm_mod_source) - 1);   // 0 = OFF: the stock LFO position
		m.fmSource = sh101::ModFmSource(getInt(P_fm_source));
		m.fmAmount = s(P_fm_amount);
		if (m.fmAmount <= 0)
			m.fmSource = sh101::ModFmSource::Off; // nothing to add: skip the work
		m.lfoRateScale = LfoScale[getInt(P_lfo_range)];
		m.lfoTrig = getInt(P_lfo_trig) != 0;
		m.triLevel = s(P_tri_level);
		return c;
	}

	