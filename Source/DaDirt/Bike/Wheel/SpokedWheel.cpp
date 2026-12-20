// SpokedWheel.cpp — the prestressed spoked wheel as a 3D frame. Engine-free.
// docs/bike/Wheel.md sections 2-4.

#include "Bike/Wheel/SpokedWheel.h"

#include <algorithm>
#include <cstdio>

namespace DaBike::Wheel
{
	namespace SpokedWheelDetail
	{
		constexpr int KDofPerNode = 6;   // ux uy uz rx ry rz, wheel frame

		/** Adds a 12x12 element matrix (local frame Lambda, rows = local axes in
		 *  the wheel frame) between nodes A and B into the global matrix K. */
		void AddElement12(std::vector<double>& K, int Dofs, int NodeA, int NodeB, const double (&Local)[12][12], const FVec3 (&Lambda)[3])
		{
			// T = blockdiag(L, L, L, L); global = T^T Local T
			double T[12][12] = {};
			for (int Block = 0; Block < 4; ++Block)
			{
				for (int R = 0; R < 3; ++R)
				{
					T[Block * 3 + R][Block * 3 + 0] = Lambda[R].X;
					T[Block * 3 + R][Block * 3 + 1] = Lambda[R].Y;
					T[Block * 3 + R][Block * 3 + 2] = Lambda[R].Z;
				}
			}
			double Tmp[12][12] = {};    // Local * T
			for (int I = 0; I < 12; ++I)
			{
				for (int J = 0; J < 12; ++J)
				{
					double Sum = 0.0;
					for (int M = 0; M < 12; ++M)
					{
						Sum += Local[I][M] * T[M][J];
					}
					Tmp[I][J] = Sum;
				}
			}
			int Map[12];
			for (int I = 0; I < 6; ++I)
			{
				Map[I] = NodeA * KDofPerNode + I;
				Map[6 + I] = NodeB * KDofPerNode + I;
			}
			for (int I = 0; I < 12; ++I)
			{
				for (int J = 0; J < 12; ++J)
				{
					double Sum = 0.0;
					for (int M = 0; M < 12; ++M)
					{
						Sum += T[M][I] * Tmp[M][J];
					}
					K[static_cast<size_t>(Map[I]) * Dofs + Map[J]] += Sum;
				}
			}
		}

		double WrapPi(double A)
		{
			while (A > KPi)
			{
				A -= 2.0 * KPi;
			}
			while (A < -KPi)
			{
				A += 2.0 * KPi;
			}
			return A;
		}

		/** Nodal weights for a load spread elliptically over +/- HalfAngle about the centre node. */
		std::vector<double> SpreadWeights(int NodeCount, int CentreNode, double HalfAngleRad)
		{
			std::vector<double> W(static_cast<size_t>(NodeCount), 0.0);
			const double Step = 2.0 * KPi / NodeCount;
			if (HalfAngleRad < 0.5 * Step)
			{
				W[static_cast<size_t>(CentreNode)] = 1.0;
				return W;
			}
			double Sum = 0.0;
			for (int N = 0; N < NodeCount; ++N)
			{
				const double D = WrapPi((N - CentreNode) * Step) / HalfAngleRad;
				const double V = D * D < 1.0 ? std::sqrt(1.0 - D * D) : 0.0;
				W[static_cast<size_t>(N)] = V;
				Sum += V;
			}
			for (double& V : W)
			{
				V /= Sum;
			}
			return W;
		}
	}

	// -----------------------------------------------------------------------
	// Reference specs
	// -----------------------------------------------------------------------

	FSpokedWheelSpec RearSpokedWheelSpec()
	{
		FSpokedWheelSpec Spec;     // the struct defaults are the rear rim and spokes
		// Rear hub flanges. Nobody publishes these; they set the spoke length
		// and the bracing angle. [typical, confirm: measure the YZ rear hub]
		Spec.Hub.FlangeDiameterLeftM = 0.110;
		Spec.Hub.FlangeDiameterRightM = 0.110;
		Spec.Hub.FlangeOffsetLeftM = 0.038;
		Spec.Hub.FlangeOffsetRightM = 0.038;
		Spec.Hub.Crosses = 3;                    // [typical, confirm: count on the bike]
		return Spec;
	}

	FSpokedWheelSpec FrontSpokedWheelSpec()
	{
		FSpokedWheelSpec Spec;
		Spec.Rim.BeadSeatDiameterM = 21.0 * KInchToM;   // ETRTO code 21 = 533.4 mm [catalogue: ETRTO]
		Spec.Rim.InnerWidthM = 1.60 * KInchToM;         // 21 x 1.60 [manual, OSM 2027 p. 2-5; CAT27 "RIM (160-21)" 94416-21059-00]
		// No maker publishes MX rim masses. The rear's 1,707 g (D.I.D) scaled by
		// Warp 9's front/rear listed weights (1,619 / 1,941 g, shipped). [derived, confirm by weighing]
		Spec.Rim.MassKg = 1.707 * 1619.0 / 1941.0;
		Spec.Spoke.DiameterM = 0.148 * KInchToM;        // 9 gauge, 3.76 mm [catalogue: Buchanan's Yamaha YZ front kit; confirm OEM]
		Spec.Spoke.ThreadMajorDiameterM = 4.0e-3;       // [typical, confirm]
		Spec.Spoke.ThreadPitchM = 0.70e-3;              // [typical, confirm]
		Spec.Hub.FlangeDiameterLeftM = 0.090;            // [typical, confirm: measure the YZ front hub]
		Spec.Hub.FlangeDiameterRightM = 0.090;
		Spec.Hub.FlangeOffsetLeftM = 0.034;              // [typical, confirm]
		Spec.Hub.FlangeOffsetRightM = 0.034;
		Spec.Hub.Crosses = 3;                            // [typical, confirm]
		return Spec;
	}

	// -----------------------------------------------------------------------
	// Rim section
	// -----------------------------------------------------------------------

	FRimSection DeriveRimSection(const FRimSpec& Rim)
	{
		FRimSection Out;
		const double Wi = Rim.InnerWidthM;
		const double H = Rim.ProfileHeightM;
		Out.FlangeTipRadiusM = 0.5 * Rim.BeadSeatDiameterM + Rim.FlangeHeightM;
		Out.UndersideRadiusM = Out.FlangeTipRadiusM - H;

		// Uniform wall t: area = t (Wi + 2H) exactly for this U (base Wi + 2t wide,
		// flanges H - t tall). Mass = density x area x 2 pi x centroid radius (Pappus).
		double T = 0.0;
		double Yc = 0.5 * H;
		for (int It = 0; It < 8; ++It)
		{
			const double Rc = Out.UndersideRadiusM + Yc;
			const double Area = Rim.MassKg / (Rim.DensityKgPerM3 * 2.0 * KPi * Rc);
			T = Area / (Wi + 2.0 * H);
			const double Wo = Wi + 2.0 * T;
			const double ABase = Wo * T;
			const double AFlanges = 2.0 * T * (H - T);
			Yc = (ABase * 0.5 * T + AFlanges * (T + 0.5 * (H - T))) / (ABase + AFlanges);
		}
		const double Wo = Wi + 2.0 * T;
		const double ABase = Wo * T;
		const double FlangeH = H - T;
		const double AFlange = T * FlangeH;
		Out.WallThicknessM = T;
		Out.AreaM2 = ABase + 2.0 * AFlange;
		Out.CentroidRadiusM = Out.UndersideRadiusM + Yc;
		Out.SpokeSeatRadiusM = Out.UndersideRadiusM + T;   // nipple heads bear on top of the spoke bed

		const double YBase = 0.5 * T;
		const double YFlange = T + 0.5 * FlangeH;
		Out.IzzM4 = Wo * T * T * T / 12.0 + ABase * Square(YBase - Yc)
			+ 2.0 * (T * FlangeH * FlangeH * FlangeH / 12.0 + AFlange * Square(YFlange - Yc));
		const double ZFlange = 0.5 * Wo - 0.5 * T;
		Out.IrrM4 = T * Wo * Wo * Wo / 12.0
			+ 2.0 * (FlangeH * T * T * T / 12.0 + AFlange * ZFlange * ZFlange);
		Out.JM4 = (Wo * T * T * T + 2.0 * FlangeH * T * T * T) / 3.0;
		return Out;
	}

	// -----------------------------------------------------------------------
	// Closed forms
	// -----------------------------------------------------------------------

	double SpokeLengthM(double ErdM, double FlangeDiameterM, double FlangeOffsetM, int Crosses, int SpokeCount, double FlangeHoleDiameterM)
	{
		const double R = 0.5 * ErdM;
		const double Rh = 0.5 * FlangeDiameterM;
		const double Angle = 4.0 * KPi * Crosses / SpokeCount;
		const double L2 = R * R + Rh * Rh + FlangeOffsetM * FlangeOffsetM - 2.0 * R * Rh * std::cos(Angle);
		return std::sqrt(std::max(L2, 0.0)) - 0.5 * FlangeHoleDiameterM;
	}

	double NippleTorqueToTensionN(const FSpokeSpec& Spoke)
	{
		if (Spoke.MeasuredTensionN > 0.0)
		{
			return Spoke.MeasuredTensionN;
		}
		// ISO 16047 / VDI 2230: T = F (0.16 P + 0.58 mu_t d2 + mu_b r_b), with
		// d2 the pitch diameter (d - 0.6495 P for an ISO metric thread) and r_b
		// the mean radius of the nipple's bearing ring.
		const double P = Spoke.ThreadPitchM;
		const double D2 = Spoke.ThreadMajorDiameterM - 0.6495 * P;
		const double Rb = 0.25 * (Spoke.NippleSeatOuterDiameterM + Spoke.ThreadMajorDiameterM);
		const double Lever = 0.16 * P + 0.58 * Spoke.ThreadFriction * D2 + Spoke.SeatFriction * Rb;
		return Spoke.NippleTorqueNm / Lever;
	}

	double SpokeFoundationStiffness(const FSpokedWheelStructure& S)
	{
		// Gavin 1996 eq. 4-5: k = N E A / (2 pi R) x mean over the two sides of cos^2(alpha) / L_eff,
		// alpha the angle of the spoke to the wheel's radius (in and out of plane).
		double Sum = 0.0;
		for (int Side = 0; Side < 2; ++Side)
		{
			const double Rh = Side == 0 ? S.FlangeRadiusLeftM : S.FlangeRadiusRightM;
			const double H = Side == 0 ? S.FlangeOffsetLeftM : S.FlangeOffsetRightM;
			const double Angle = 4.0 * KPi * S.Crosses / S.SpokeCount;
			const double R = S.RimRadiusM;
			const double L = std::sqrt(R * R + Rh * Rh + H * H - 2.0 * R * Rh * std::cos(Angle));
			const double CosA = (L * L - H * H + R * R - Rh * Rh) / (2.0 * R * L);
			Sum += 0.5 * CosA * CosA / (L - S.SpokeRigidEndM);
		}
		return S.SpokeCount * S.SpokeModulusPa * S.SpokeAreaM2 * Sum / (2.0 * KPi * S.RimRadiusM);
	}

	double HetenyiRadialStiffnessNPerM(double RimRadiusM, double FoundationNPerM2, double EIzzNm2)
	{
		const double R = RimRadiusM;
		const double Eta = std::sqrt(R * R * R * R * FoundationNPerM2 / EIzzNm2 + 1.0);
		const double Alpha = std::sqrt(0.5 * (Eta - 1.0));
		const double Beta = std::sqrt(0.5 * (Eta + 1.0));
		const double Ap = Alpha * KPi;
		const double Bp = Beta * KPi;
		// sinh and cosh overflow past ~710; the ratio tends to its limit long before that.
		double Ratio;
		if (Ap > 30.0)
		{
			Ratio = Beta / Eta;
		}
		else
		{
			const double Sh = std::sinh(Ap);
			const double Ch = std::cosh(Ap);
			Ratio = (Beta * Sh * Ch + Alpha * std::sin(Bp) * std::cos(Bp)) / (Eta * (Sh * Sh + Square(std::sin(Bp))));
		}
		// Gavin's eq. 6 prints the two bracket terms the other way round, which
		// is negative; this order is positive, tends to P / (pi R k) for a soft
		// foundation, and reproduces his Figure 5 (see bench "spokes").
		const double Delta = R * R * R / (4.0 * Alpha * Beta * EIzzNm2) * (Ratio - 2.0 * Alpha * Beta / (KPi * Eta * Eta));
		return 1.0 / Delta;
	}

	// -----------------------------------------------------------------------
	// The frame model
	// -----------------------------------------------------------------------

	bool FSpokedWheelModel::Build(const FSpokedWheelStructure& InStructure)
	{
		S = InStructure;
		if (S.SpokeCount < 8 || S.SpokeCount % 4 != 0 || S.ElementsPerSpan < 1 || S.RimRadiusM <= 0.0)
		{
			return false;
		}
		const int Nodes = S.SpokeCount * S.ElementsPerSpan;
		Dofs = Nodes * SpokedWheelDetail::KDofPerNode;
		NodePos.assign(static_cast<size_t>(Nodes), FVec3{});
		const double Phi0 = -0.5 * KPi;
		for (int N = 0; N < Nodes; ++N)
		{
			const double Phi = Phi0 + 2.0 * KPi * N / Nodes;
			NodePos[static_cast<size_t>(N)] = FVec3{ S.RimRadiusM * std::cos(Phi), 0.0, S.RimRadiusM * std::sin(Phi) };
		}

		SpokeList.assign(static_cast<size_t>(S.SpokeCount), FSpokeLayout{});
		const double CrossAngle = 4.0 * KPi * S.Crosses / S.SpokeCount;
		double RadialSum = 0.0;
		for (int I = 0; I < S.SpokeCount; ++I)
		{
			FSpokeLayout& Sp = SpokeList[static_cast<size_t>(I)];
			Sp.RimNode = I * S.ElementsPerSpan;
			Sp.bLeft = (I % 2) == 0;
			Sp.Direction = ((I / 2) % 2) == 0 ? 1 : -1;
			Sp.RimAngleRad = Phi0 + 2.0 * KPi * I / S.SpokeCount;
			Sp.RimPoint = NodePos[static_cast<size_t>(Sp.RimNode)];
			const double Psi = Sp.RimAngleRad + Sp.Direction * CrossAngle;
			const double Rh = Sp.bLeft ? S.FlangeRadiusLeftM : S.FlangeRadiusRightM;
			const double Y = Sp.bLeft ? S.FlangeOffsetLeftM : -S.FlangeOffsetRightM;
			Sp.HubPoint = FVec3{ Rh * std::cos(Psi), Y, Rh * std::sin(Psi) };
			const FVec3 D = Sp.HubPoint - Sp.RimPoint;
			Sp.LengthM = Length(D);
			Sp.UnitToHub = D * (1.0 / Sp.LengthM);
			Sp.ElasticLengthM = std::max(Sp.LengthM - S.SpokeRigidEndM, 0.25 * Sp.LengthM);
			Sp.AxialStiffnessNPerM = S.SpokeModulusPa * S.SpokeAreaM2 / Sp.ElasticLengthM;
			Sp.PreTensionN = Sp.bLeft ? S.TensionLeftN : S.TensionRightN;
			// In-plane inward component of the pull, for the hoop compression.
			const FVec3 Inward = Normalised(FVec3{ -Sp.RimPoint.X, 0.0, -Sp.RimPoint.Z });
			RadialSum += Sp.PreTensionN * Dot(Sp.UnitToHub, Inward);
		}
		// A ring pulled inward by a uniform line load q carries hoop compression q R;
		// q = sum(T cos) / (2 pi R), so N = sum(T cos) / (2 pi).
		HoopCompressionN = RadialSum / (2.0 * KPi);
		return true;
	}

	void FSpokedWheelModel::AddRim(std::vector<double>& K, double ElasticScale, double GeometricScale) const
	{
		const int Nodes = NodeCount();
		const double AxialForce = -HoopCompressionN * GeometricScale;    // tension positive
		for (int N = 0; N < Nodes; ++N)
		{
			const int A = N;
			const int B = (N + 1) % Nodes;
			const FVec3 Chord = NodePos[static_cast<size_t>(B)] - NodePos[static_cast<size_t>(A)];
			const double L = Length(Chord);
			FVec3 Lambda[3];
			Lambda[0] = Chord * (1.0 / L);
			Lambda[2] = FVec3{ 0.0, 1.0, 0.0 };                 // local z = axle: in-plane bending is about it
			Lambda[1] = Cross(Lambda[2], Lambda[0]);           // in-plane, normal to the chord

			double Kl[12][12] = {};
			if (ElasticScale != 0.0)
			{
				const double Ea = S.RimEAN / L * ElasticScale;
				const double Gj = S.RimGJNm2 / L * ElasticScale;
				const double Ez = S.RimEIzzNm2 * ElasticScale;     // bending in the local x-y plane (v, theta_z)
				const double Ey = S.RimEIrrNm2 * ElasticScale;     // bending in the local x-z plane (w, theta_y)
				const double L2 = L * L;
				const double L3 = L2 * L;
				Kl[0][0] = Ea; Kl[0][6] = -Ea; Kl[6][0] = -Ea; Kl[6][6] = Ea;
				Kl[3][3] = Gj; Kl[3][9] = -Gj; Kl[9][3] = -Gj; Kl[9][9] = Gj;
				// v1=1, rz1=5, v2=7, rz2=11
				const int Iv[4] = { 1, 5, 7, 11 };
				const double Bz[4][4] = {
					{ 12.0 * Ez / L3, 6.0 * Ez / L2, -12.0 * Ez / L3, 6.0 * Ez / L2 },
					{ 6.0 * Ez / L2, 4.0 * Ez / L, -6.0 * Ez / L2, 2.0 * Ez / L },
					{ -12.0 * Ez / L3, -6.0 * Ez / L2, 12.0 * Ez / L3, -6.0 * Ez / L2 },
					{ 6.0 * Ez / L2, 2.0 * Ez / L, -6.0 * Ez / L2, 4.0 * Ez / L } };
				// w1=2, ry1=4, w2=8, ry2=10
				const int Iw[4] = { 2, 4, 8, 10 };
				const double By[4][4] = {
					{ 12.0 * Ey / L3, -6.0 * Ey / L2, -12.0 * Ey / L3, -6.0 * Ey / L2 },
					{ -6.0 * Ey / L2, 4.0 * Ey / L, 6.0 * Ey / L2, 2.0 * Ey / L },
					{ -12.0 * Ey / L3, 6.0 * Ey / L2, 12.0 * Ey / L3, 6.0 * Ey / L2 },
					{ -6.0 * Ey / L2, 2.0 * Ey / L, 6.0 * Ey / L2, 4.0 * Ey / L } };
				for (int R = 0; R < 4; ++R)
				{
					for (int C = 0; C < 4; ++C)
					{
						Kl[Iv[R]][Iv[C]] += Bz[R][C];
						Kl[Iw[R]][Iw[C]] += By[R][C];
					}
				}
			}
			if (GeometricScale != 0.0)
			{
				// Consistent geometric stiffness of a beam-column with axial force P
				// (McGuire, Gallagher & Ziemian, Matrix Structural Analysis, 2nd ed., ch. 9).
				const double P = AxialForce;
				const double C = P / (30.0 * L);
				const int Iv[4] = { 1, 5, 7, 11 };
				const double Gz[4][4] = {
					{ 36.0, 3.0 * L, -36.0, 3.0 * L },
					{ 3.0 * L, 4.0 * L * L, -3.0 * L, -L * L },
					{ -36.0, -3.0 * L, 36.0, -3.0 * L },
					{ 3.0 * L, -L * L, -3.0 * L, 4.0 * L * L } };
				const int Iw[4] = { 2, 4, 8, 10 };
				const double Gy[4][4] = {
					{ 36.0, -3.0 * L, -36.0, -3.0 * L },
					{ -3.0 * L, 4.0 * L * L, 3.0 * L, -L * L },
					{ -36.0, 3.0 * L, 36.0, 3.0 * L },
					{ -3.0 * L, -L * L, 3.0 * L, 4.0 * L * L } };
				for (int R = 0; R < 4; ++R)
				{
					for (int Cc = 0; Cc < 4; ++Cc)
					{
						Kl[Iv[R]][Iv[Cc]] += C * Gz[R][Cc];
						Kl[Iw[R]][Iw[Cc]] += C * Gy[R][Cc];
					}
				}
				const double Gt = P * S.RimIzzPlusIrrM4 / (S.RimAreaM2 * L);
				Kl[3][3] += Gt; Kl[3][9] -= Gt; Kl[9][3] -= Gt; Kl[9][9] += Gt;
			}
			SpokedWheelDetail::AddElement12(K, Dofs, A, B, Kl, Lambda);
		}
	}

	void FSpokedWheelModel::AddSpoke(std::vector<double>& K, const FSpokeLayout& Spoke, double ElasticScale, double TensionForGeometryN) const
	{
		// A bar from a fixed hub hole to the rim node: E A / L_eff along the
		// spoke, plus the string stiffness T / L across it (geometric).
		const double Ka = Spoke.AxialStiffnessNPerM * ElasticScale;
		const double Kg = TensionForGeometryN / Spoke.LengthM;
		const double E[3] = { Spoke.UnitToHub.X, Spoke.UnitToHub.Y, Spoke.UnitToHub.Z };
		const int Base = Spoke.RimNode * SpokedWheelDetail::KDofPerNode;
		for (int R = 0; R < 3; ++R)
		{
			for (int C = 0; C < 3; ++C)
			{
				const double Outer = E[R] * E[C];
				const double Id = R == C ? 1.0 : 0.0;
				K[static_cast<size_t>(Base + R) * Dofs + Base + C] += Ka * Outer + Kg * (Id - Outer);
			}
		}
	}

	FWheelLoadResult FSpokedWheelModel::Solve(const FWheelLoadCase& Case) const
	{
		FWheelLoadResult Res;
		const int Nodes = NodeCount();
		const int SpokeCount = static_cast<int>(SpokeList.size());
		Res.TensionN.assign(static_cast<size_t>(SpokeCount), 0.0);
		Res.DeltaN.assign(static_cast<size_t>(SpokeCount), 0.0);
		if (Nodes == 0)
		{
			return Res;
		}
		const double Geo = Case.bPrestressStiffness ? 1.0 : 0.0;
		std::vector<double> KRim(static_cast<size_t>(Dofs) * Dofs, 0.0);
		AddRim(KRim, 1.0, Geo);

		const std::vector<double> W = LoadWeights(Case);
		std::vector<bool> Active(static_cast<size_t>(SpokeCount), true);
		std::vector<double> U;
		const int MaxIterations = 60;
		for (int It = 0; It < MaxIterations; ++It)
		{
			Res.Iterations = It + 1;
			std::vector<double> K = KRim;
			std::vector<double> F(static_cast<size_t>(Dofs), 0.0);
			for (int N = 0; N < Nodes; ++N)
			{
				const double Wn = W[static_cast<size_t>(N)];
				if (Wn != 0.0)
				{
					F[static_cast<size_t>(N) * 6 + 0] += Case.LoadN.X * Wn;
					F[static_cast<size_t>(N) * 6 + 1] += Case.LoadN.Y * Wn;
					F[static_cast<size_t>(N) * 6 + 2] += Case.LoadN.Z * Wn;
				}
			}
			for (int I = 0; I < SpokeCount; ++I)
			{
				const FSpokeLayout& Sp = SpokeList[static_cast<size_t>(I)];
				if (Active[static_cast<size_t>(I)])
				{
					AddSpoke(K, Sp, 1.0, Geo * Sp.PreTensionN);
				}
				else
				{
					// A slack spoke no longer pulls: take its pre-tension pull T0 e off the rim.
					const size_t Base = static_cast<size_t>(Sp.RimNode) * 6;
					F[Base + 0] -= Sp.PreTensionN * Sp.UnitToHub.X;
					F[Base + 1] -= Sp.PreTensionN * Sp.UnitToHub.Y;
					F[Base + 2] -= Sp.PreTensionN * Sp.UnitToHub.Z;
				}
			}
			if (!WheelMath::CholeskyFactor(K, Dofs))
			{
				Res.bSolved = false;
				return Res;
			}
			WheelMath::CholeskySolve(K, Dofs, F);
			U = F;

			bool bChanged = false;
			Res.SlackCount = 0;
			for (int I = 0; I < SpokeCount; ++I)
			{
				const FSpokeLayout& Sp = SpokeList[static_cast<size_t>(I)];
				const size_t Base = static_cast<size_t>(Sp.RimNode) * 6;
				const FVec3 Ur{ U[Base], U[Base + 1], U[Base + 2] };
				const double Stretch = -Dot(Sp.UnitToHub, Ur);      // rim moving toward the hub shortens the spoke
				const double Would = Sp.PreTensionN + Sp.AxialStiffnessNPerM * Stretch;
				const bool bTaut = !Case.bAllowSlack || Would > 0.0;
				if (bTaut != Active[static_cast<size_t>(I)])
				{
					bChanged = true;
					Active[static_cast<size_t>(I)] = bTaut;
				}
				Res.TensionN[static_cast<size_t>(I)] = bTaut ? Would : 0.0;
				Res.DeltaN[static_cast<size_t>(I)] = Res.TensionN[static_cast<size_t>(I)] - Sp.PreTensionN;
				Res.SlackCount += bTaut ? 0 : 1;
			}
			if (!bChanged)
			{
				Res.bSolved = true;
				break;
			}
		}

		if (Res.bSolved)
		{
			Measure(Case, W, U, Res);
		}
		return Res;
	}

	std::vector<double> FSpokedWheelModel::LoadWeights(const FWheelLoadCase& Case) const
	{
		const int Nodes = NodeCount();
		std::vector<double> W = SpokedWheelDetail::SpreadWeights(Nodes, Case.CentreNode, Case.SpreadHalfAngleRad);
		if (!Case.NodeShares.empty())
		{
			std::fill(W.begin(), W.end(), 0.0);
			const int Count = static_cast<int>(Case.NodeShares.size());
			double Sum = 0.0;
			for (double V : Case.NodeShares)
			{
				Sum += V;
			}
			for (int I = 0; I < Count; ++I)
			{
				const int Node = ((Case.CentreNode + I - Count / 2) % Nodes + Nodes) % Nodes;
				W[static_cast<size_t>(Node)] += Case.NodeShares[static_cast<size_t>(I)] / Sum;
			}
		}
		return W;
	}

	void FSpokedWheelModel::Measure(const FWheelLoadCase& Case, const std::vector<double>& W, const std::vector<double>& U, FWheelLoadResult& Res) const
	{
		const double LoadMag = Length(Case.LoadN);
		if (LoadMag <= 0.0)
		{
			return;
		}
		const FVec3 Dir = Case.LoadN * (1.0 / LoadMag);
		double Disp = 0.0;
		for (int N = 0; N < NodeCount(); ++N)
		{
			const double Wn = W[static_cast<size_t>(N)];
			if (Wn != 0.0)
			{
				const size_t Base = static_cast<size_t>(N) * 6;
				const FVec3 Un{ U[Base], U[Base + 1], U[Base + 2] };
				Disp += Wn * Dot(Un, Dir);
			}
		}
		Res.DisplacementM = Disp;
		Res.StiffnessNPerM = Disp > 0.0 ? LoadMag / Disp : 0.0;
	}

	std::vector<FWheelLoadResult> FSpokedWheelModel::SolveLinear(const std::vector<FWheelLoadCase>& Cases, bool bPrestressStiffness) const
	{
		std::vector<FWheelLoadResult> Out(Cases.size());
		const int SpokeCount = static_cast<int>(SpokeList.size());
		const double Geo = bPrestressStiffness ? 1.0 : 0.0;
		std::vector<double> K(static_cast<size_t>(Dofs) * Dofs, 0.0);
		AddRim(K, 1.0, Geo);
		for (const FSpokeLayout& Sp : SpokeList)
		{
			AddSpoke(K, Sp, 1.0, Geo * Sp.PreTensionN);
		}
		if (Dofs == 0 || !WheelMath::CholeskyFactor(K, Dofs))
		{
			return Out;
		}
		for (size_t C = 0; C < Cases.size(); ++C)
		{
			const FWheelLoadCase& Case = Cases[C];
			FWheelLoadResult& Res = Out[C];
			const std::vector<double> W = LoadWeights(Case);
			std::vector<double> U(static_cast<size_t>(Dofs), 0.0);
			for (int N = 0; N < NodeCount(); ++N)
			{
				const double Wn = W[static_cast<size_t>(N)];
				U[static_cast<size_t>(N) * 6 + 0] = Case.LoadN.X * Wn;
				U[static_cast<size_t>(N) * 6 + 1] = Case.LoadN.Y * Wn;
				U[static_cast<size_t>(N) * 6 + 2] = Case.LoadN.Z * Wn;
			}
			WheelMath::CholeskySolve(K, Dofs, U);
			Res.TensionN.assign(static_cast<size_t>(SpokeCount), 0.0);
			Res.DeltaN.assign(static_cast<size_t>(SpokeCount), 0.0);
			for (int I = 0; I < SpokeCount; ++I)
			{
				const FSpokeLayout& Sp = SpokeList[static_cast<size_t>(I)];
				const size_t Base = static_cast<size_t>(Sp.RimNode) * 6;
				const double Stretch = -Dot(Sp.UnitToHub, FVec3{ U[Base], U[Base + 1], U[Base + 2] });
				Res.DeltaN[static_cast<size_t>(I)] = Sp.AxialStiffnessNPerM * Stretch;
				Res.TensionN[static_cast<size_t>(I)] = Sp.PreTensionN + Res.DeltaN[static_cast<size_t>(I)];
				Res.SlackCount += Res.TensionN[static_cast<size_t>(I)] > 0.0 ? 0 : 1;
			}
			Res.Iterations = 1;
			Res.bSolved = true;
			Measure(Case, W, U, Res);
		}
		return Out;
	}

	bool FSpokedWheelModel::FactorAt(double TensionScale) const
	{
		std::vector<double> K(static_cast<size_t>(Dofs) * Dofs, 0.0);
		AddRim(K, 1.0, TensionScale);
		for (const FSpokeLayout& Sp : SpokeList)
		{
			AddSpoke(K, Sp, 1.0, TensionScale * Sp.PreTensionN);
		}
		return WheelMath::CholeskyFactor(K, Dofs);
	}

	double FSpokedWheelModel::BucklingTensionScale() const
	{
		if (Dofs == 0 || !FactorAt(0.0))
		{
			return 0.0;
		}
		double Lo = 0.0;
		double Hi = 1.0;
		while (FactorAt(Hi))
		{
			Lo = Hi;
			Hi *= 2.0;
			if (Hi > 4096.0)
			{
				return Hi;     // effectively never buckles
			}
		}
		for (int It = 0; It < 40 && (Hi - Lo) > 1.0e-3 * Hi; ++It)
		{
			const double Mid = 0.5 * (Lo + Hi);
			if (FactorAt(Mid))
			{
				Lo = Mid;
			}
			else
			{
				Hi = Mid;
			}
		}
		return 0.5 * (Lo + Hi);
	}

	// -----------------------------------------------------------------------
	// Runtime influence table
	// -----------------------------------------------------------------------

	double FSpokeInfluence::TensionN(int SpokeIndex, double WheelAngleRad, double RadialN, double TangentialN, double LateralN) const
	{
		if (SpokeCount == 0)
		{
			return 0.0;
		}
		// Turning the wheel forward by theta brings hole theta / step to the contact
		// (forward spin carries the holes behind the contact down onto it).
		const double Step = 2.0 * KPi / SpokeCount;
		double C = WheelAngleRad / Step;
		C -= SpokeCount * std::floor(C / SpokeCount);
		const int C0 = static_cast<int>(std::floor(C));
		const double Frac = C - C0;
		double Value = 0.0;
		for (int K = 0; K < 2; ++K)
		{
			const int Hole = (C0 + K) % SpokeCount;
			const int Class = Hole % 4;              // the lacing repeats every 4 holes
			const int Shift = Hole - Class;
			const int Rel = ((SpokeIndex - Shift) % SpokeCount + SpokeCount) % SpokeCount;
			const double Wk = K == 0 ? 1.0 - Frac : Frac;
			Value += Wk * (RadialN * RadialPerN[Class][static_cast<size_t>(Rel)]
				+ TangentialN * TangentialPerN[Class][static_cast<size_t>(Rel)]
				+ LateralN * LateralPerN[Class][static_cast<size_t>(Rel)]);
		}
		return PreTensionN[static_cast<size_t>(SpokeIndex)] + Value;
	}

	double FSpokeInfluence::MinTensionN(double WheelAngleRad, double RadialN, double TangentialN, double LateralN) const
	{
		double Min = 1.0e30;
		for (int I = 0; I < SpokeCount; ++I)
		{
			Min = std::min(Min, TensionN(I, WheelAngleRad, RadialN, TangentialN, LateralN));
		}
		return Min;
	}

	// -----------------------------------------------------------------------
	// Deriving a wheel
	// -----------------------------------------------------------------------

	FSpokedWheelStructure MakeStructure(const FSpokedWheelSpec& Spec, const FRimSection& Section, double TensionLeftN, double TensionRightN)
	{
		FSpokedWheelStructure St;
		St.SpokeCount = Spec.Rim.HoleCount;
		St.Crosses = Spec.Hub.Crosses;
		St.ElementsPerSpan = Spec.ElementsPerSpan;
		// Spokes act at the rim's neutral axis; the stretch of the part inside
		// the nipple and the rim is removed through the rigid end (Gavin 1996).
		St.RimRadiusM = Section.CentroidRadiusM;
		St.RimEAN = Spec.Rim.YoungsModulusPa * Section.AreaM2;
		St.RimEIzzNm2 = Spec.Rim.YoungsModulusPa * Section.IzzM4;
		St.RimEIrrNm2 = Spec.Rim.YoungsModulusPa * Section.IrrM4;
		St.RimGJNm2 = Spec.Rim.ShearModulusPa * Section.JM4;
		St.RimAreaM2 = Section.AreaM2;
		St.RimIzzPlusIrrM4 = Section.IzzM4 + Section.IrrM4;
		St.FlangeRadiusLeftM = 0.5 * Spec.Hub.FlangeDiameterLeftM;
		St.FlangeRadiusRightM = 0.5 * Spec.Hub.FlangeDiameterRightM;
		St.FlangeOffsetLeftM = Spec.Hub.FlangeOffsetLeftM;
		St.FlangeOffsetRightM = Spec.Hub.FlangeOffsetRightM;
		St.SpokeAreaM2 = 0.25 * KPi * Square(Spec.Spoke.DiameterM);
		St.SpokeModulusPa = Spec.Spoke.YoungsModulusPa;
		// The rigid end is measured from the spoke seat; the neutral axis sits
		// above the seat by (centroid - seat), which is rigid rim too.
		St.SpokeRigidEndM = Spec.Spoke.RigidEndLengthM + (Section.CentroidRadiusM - Section.SpokeSeatRadiusM);
		St.TensionLeftN = TensionLeftN;
		St.TensionRightN = TensionRightN;
		return St;
	}

	FSpokedWheelDerived DeriveSpokedWheel(const FSpokedWheelSpec& Spec, double ContactSpreadHalfAngleRad)
	{
		FSpokedWheelDerived D;
		D.Rim = DeriveRimSection(Spec.Rim);
		const double Erd = D.Rim.EffectiveRimDiameterM();
		D.SpokeLengthLeftM = SpokeLengthM(Erd, Spec.Hub.FlangeDiameterLeftM, Spec.Hub.FlangeOffsetLeftM, Spec.Hub.Crosses, Spec.Rim.HoleCount, Spec.Hub.SpokeHoleDiameterM);
		D.SpokeLengthRightM = SpokeLengthM(Erd, Spec.Hub.FlangeDiameterRightM, Spec.Hub.FlangeOffsetRightM, Spec.Hub.Crosses, Spec.Rim.HoleCount, Spec.Hub.SpokeHoleDiameterM);

		// Lateral balance of a dished wheel: T_L (H_L / L_L) = T_R (H_R / L_R).
		// The side with the smaller bracing needs the higher tension; it gets
		// what the nipple torque gives and the other side follows.
		D.TorqueTensionN = NippleTorqueToTensionN(Spec.Spoke);
		FSpokedWheelModel Probe;
		Probe.Build(MakeStructure(Spec, D.Rim, D.TorqueTensionN, D.TorqueTensionN));
		const double SinL = std::fabs(Probe.Spokes()[0].UnitToHub.Y);
		const double SinR = std::fabs(Probe.Spokes()[1].UnitToHub.Y);
		D.BracingAngleLeftRad = std::asin(SinL);
		D.BracingAngleRightRad = std::asin(SinR);
		D.PreTensionLeftN = D.TorqueTensionN * (SinL > SinR ? SinR / SinL : 1.0);
		D.PreTensionRightN = D.TorqueTensionN * (SinR > SinL ? SinL / SinR : 1.0);
		const double WireArea = 0.25 * KPi * Square(Spec.Spoke.DiameterM);
		D.SpokeStressPa = std::max(D.PreTensionLeftN, D.PreTensionRightN) / WireArea;

		D.Structure = MakeStructure(Spec, D.Rim, D.PreTensionLeftN, D.PreTensionRightN);
		D.Model.Build(D.Structure);
		D.RimHoopCompressionN = D.Model.RimCompressionN();
		D.RimHoopStressPa = D.RimHoopCompressionN / D.Rim.AreaM2;

		// One factorisation, prestressed, every spoke taut: the stiffness at the
		// contact (load spread by the tyre) and the influence lines for the
		// runtime table (contact centred on holes 0..3, the lacing's period).
		const double RefLoadN = 1000.0;
		std::vector<FWheelLoadCase> Cases;
		for (int C = 0; C < 4; ++C)
		{
			FWheelLoadCase Unit;
			Unit.CentreNode = D.Model.SpokeNode(C);
			Unit.SpreadHalfAngleRad = ContactSpreadHalfAngleRad;
			Unit.LoadN = FVec3{ 0.0, 0.0, RefLoadN };
			Cases.push_back(Unit);
			Unit.LoadN = FVec3{ -RefLoadN, 0.0, 0.0 };
			Cases.push_back(Unit);
			Unit.LoadN = FVec3{ 0.0, RefLoadN, 0.0 };
			Cases.push_back(Unit);
		}
		const std::vector<FWheelLoadResult> Lin = D.Model.SolveLinear(Cases, true);
		D.RadialStiffnessNPerM = Lin[0].StiffnessNPerM;
		D.TangentialStiffnessNPerM = Lin[1].StiffnessNPerM;
		D.LateralStiffnessNPerM = Lin[2].StiffnessNPerM;
		D.BucklingTensionScale = D.Model.BucklingTensionScale();

		const int N = Spec.Rim.HoleCount;
		D.Influence.SpokeCount = N;
		D.Influence.PreTensionN.resize(static_cast<size_t>(N));
		for (int I = 0; I < N; ++I)
		{
			D.Influence.PreTensionN[static_cast<size_t>(I)] = D.Model.Spokes()[static_cast<size_t>(I)].PreTensionN;
		}
		double FirstSlack = 1.0e30;
		for (int C = 0; C < 4; ++C)
		{
			const FWheelLoadResult& Rr = Lin[static_cast<size_t>(3 * C)];
			const FWheelLoadResult& Rt = Lin[static_cast<size_t>(3 * C + 1)];
			const FWheelLoadResult& Rl = Lin[static_cast<size_t>(3 * C + 2)];
			D.Influence.RadialPerN[C].resize(static_cast<size_t>(N));
			D.Influence.TangentialPerN[C].resize(static_cast<size_t>(N));
			D.Influence.LateralPerN[C].resize(static_cast<size_t>(N));
			for (int I = 0; I < N; ++I)
			{
				const size_t Ix = static_cast<size_t>(I);
				D.Influence.RadialPerN[C][Ix] = Rr.DeltaN[Ix] / RefLoadN;
				D.Influence.TangentialPerN[C][Ix] = Rt.DeltaN[Ix] / RefLoadN;
				D.Influence.LateralPerN[C][Ix] = Rl.DeltaN[Ix] / RefLoadN;
				const double Coef = Rr.DeltaN[Ix] / RefLoadN;
				if (Coef < 0.0)
				{
					FirstSlack = std::min(FirstSlack, D.Influence.PreTensionN[Ix] / -Coef);
				}
			}
		}
		D.FirstSlackRadialLoadN = FirstSlack;

		// Mass and inertia of the wires (uniform rods, exact integrals) and nipples.
		const double SeatScale = D.Rim.SpokeSeatRadiusM / D.Rim.CentroidRadiusM;
		for (const FSpokeLayout& Sp : D.Model.Spokes())
		{
			// The wire runs from the flange hole to the spoke seat (the nipple takes it from there).
			const FVec3 A = Sp.HubPoint;
			const FVec3 B{ Sp.RimPoint.X * SeatScale, 0.0, Sp.RimPoint.Z * SeatScale };
			const FVec3 Dv = B - A;
			const double M = WireArea * Length(Dv) * Spec.Spoke.DensityKgPerM3;
			D.SpokesMassKg += M;
			// r^2 = x^2 + z^2 along the rod: the mean over s in [0,1] of |A + s Dv|^2 in x-z.
			const double MeanR2 = (A.X * A.X + A.Z * A.Z) + (A.X * Dv.X + A.Z * Dv.Z) + (Dv.X * Dv.X + Dv.Z * Dv.Z) / 3.0;
			const double MeanY2 = A.Y * A.Y + A.Y * Dv.Y + Dv.Y * Dv.Y / 3.0;
			D.SpokesPolarInertiaKgM2 += M * MeanR2;
			D.SpokesDiametralInertiaKgM2 += M * (0.5 * MeanR2 + MeanY2);
			const double Rn = D.Rim.SpokeSeatRadiusM;
			D.NipplesMassKg += Spec.Spoke.NippleMassKg;
			D.SpokesPolarInertiaKgM2 += Spec.Spoke.NippleMassKg * Rn * Rn;
			D.SpokesDiametralInertiaKgM2 += Spec.Spoke.NippleMassKg * 0.5 * Rn * Rn;
		}
		return D;
	}
}

// ===========================================================================
// Bench: the wheel as a structure
// ===========================================================================

#include "Bike/Wheel/WheelAssembly.h"

namespace DaBike::Wheel::SpokesBenchDetail
{
	/** Gavin (1996) Table 2: the rear bicycle wheel he strain-gauged. Only the
	 *  rim's axial area is not given; a 450 g aluminium rim gives 86 mm2 (it
	 *  barely matters: hoop strain is a small part of the radial deflection). */
	FSpokedWheelStructure GavinWheel(int Crosses, int ElementsPerSpan)
	{
		FSpokedWheelStructure S;
		S.SpokeCount = 36;
		S.Crosses = Crosses;
		S.ElementsPerSpan = ElementsPerSpan;
		S.RimRadiusM = 0.3095;
		const double Er = 69.0e9;
		const double Gr = 26.0e9;
		const double RimArea = 0.450 / (2700.0 * 2.0 * KPi * S.RimRadiusM);
		S.RimEAN = Er * RimArea;
		S.RimEIzzNm2 = Er * 795.0e-12;
		S.RimEIrrNm2 = Er * 1200.0e-12;
		S.RimGJNm2 = Gr * 1139.0e-12;
		S.RimAreaM2 = RimArea;
		S.RimIzzPlusIrrM4 = (795.0 + 1200.0) * 1.0e-12;
		S.FlangeRadiusLeftM = 0.0222;
		S.FlangeRadiusRightM = 0.0222;
		S.FlangeOffsetLeftM = 0.0367;
		S.FlangeOffsetRightM = 0.0141;
		S.SpokeAreaM2 = 0.25 * KPi * Square(1.83e-3);
		S.SpokeModulusPa = 206.0e9;
		S.SpokeRigidEndM = 14.4e-3;
		// Dished: the right (close) flange carries ~2.6 x the left tension.
		S.TensionRightN = 1000.0;
		S.TensionLeftN = 1000.0 * (0.0141 / 0.29935) / (0.0367 / 0.30126);
		return S;
	}

	/** Load directions at rim node N, in the node's own frame: 0 radial (pushing
	 *  the rim toward the hub, as the ground does), 1 lateral (+Y), 2 tangential
	 *  (backward at the bottom of the wheel, as braking does). */
	FVec3 NodeDirection(const FSpokedWheelModel& M, int Node, int Kind)
	{
		const double Phi = -0.5 * KPi + 2.0 * KPi * Node / M.NodeCount();
		if (Kind == 0)
		{
			return FVec3{ -std::cos(Phi), 0.0, -std::sin(Phi) };
		}
		if (Kind == 1)
		{
			return FVec3{ 0.0, 1.0, 0.0 };
		}
		return FVec3{ std::sin(Phi), 0.0, -std::cos(Phi) };
	}

	double PointStiffness(const FSpokedWheelModel& M, int Kind, int Node)
	{
		FWheelLoadCase C;
		C.LoadN = NodeDirection(M, Node, Kind) * 100.0;
		C.CentreNode = Node;
		C.bPrestressStiffness = false;     // Gavin's analysis is first order
		C.bAllowSlack = false;
		return M.Solve(C).StiffnessNPerM;
	}

	void PrintTensionRow(FBench& B, const char* Label, const FWheelLoadResult& R, int BottomSpoke)
	{
		double Min = 1.0e30, Max = -1.0e30;
		for (double T : R.TensionN)
		{
			Min = std::min(Min, T);
			Max = std::max(Max, T);
		}
		B.Printf("  %-34s min %6.0f N  max %6.0f N  bottom spoke %6.0f N  slack %2d", Label, Min, Max,
			R.TensionN[static_cast<size_t>(BottomSpoke)], R.SlackCount);
	}
}

DABIKE_BENCH(WheelSpokes, "spokes", "spoked wheel as a prestressed 3D frame: Gavin's wheel, then the YZ250F front and rear")
{
	using namespace DaBike;
	using namespace DaBike::Wheel;
	using namespace DaBike::Wheel::SpokesBenchDetail;

	// ------------------------------------------------------------------ Gavin
	B.Section("validation: Gavin 1996, 36-spoke 3X bicycle wheel (Table 2), hub fixed, first-order frame");
	FSpokedWheelModel G;
	G.Build(GavinWheel(3, 2));
	const FSpokeLayout& RightSp = G.Spokes()[3];   // right flange, gains tension under drive: Gavin's "right pulling" spoke
	const FSpokeLayout& LeftSp = G.Spokes()[0];
	B.Printf("  spoke to rim neutral axis: right %.1f mm, left %.1f mm (Gavin: 299.4, 301.4)", RightSp.LengthM * 1000.0, LeftSp.LengthM * 1000.0);
	B.Check("Gavin 3X right spoke length", RightSp.LengthM * 1000.0, 299.0, 299.8, "mm", "Gavin 1996 p.7: 3X spokes 301.4 & 299.4 mm");
	B.Check("Gavin 3X left spoke length", LeftSp.LengthM * 1000.0, 301.0, 301.8, "mm", "Gavin 1996 p.7");

	const int Up = 0, Side = 1, Back = 2;     // radial, lateral, tangential at the loaded node
	const int NodeR = RightSp.RimNode;
	const double KrFe = PointStiffness(G, Up, NodeR);
	const double KFound = SpokeFoundationStiffness(G.Structure());
	const double KrEf = HetenyiRadialStiffnessNPerM(0.3095, KFound, G.Structure().RimEIzzNm2);
	B.Printf("  spoke foundation k = %.3g N/m2 (Gavin eq. 5); R^4 k / EI = %.0f", KFound, Square(Square(0.3095)) * KFound / G.Structure().RimEIzzNm2);
	B.Printf("  radial stiffness, point load at a spoke: elastic foundation (Hetenyi) %.0f N/mm, this frame %.0f N/mm (ratio %.3f)",
		KrEf * 1.0e-3, KrFe * 1.0e-3, KrFe / KrEf);
	B.Check("Gavin wheel radial stiffness, elastic foundation", KrEf * 1.0e-3, 3450.0, 3900.0, "N/mm", "Gavin Fig. 5: 3X, 1.8 mm, Izz 795 reads ~3,600; x1.034 for the 1.83 mm spokes of Table 2");
	B.Check("frame / elastic foundation, radial", KrFe / KrEf, 0.88, 0.98, "", "Gavin p.5: the frame analysis is 5-7 % below the elastic foundation");
	const double KlFe = PointStiffness(G, Side, NodeR);
	const double KtFe = PointStiffness(G, Back, NodeR);
	B.Printf("  lateral %.1f N/mm, tangential %.1f N/mm", KlFe * 1.0e-3, KtFe * 1.0e-3);
	B.Check("Gavin wheel lateral stiffness", KlFe * 1.0e-3, 62.0, 92.0, "N/mm", "Gavin Fig. 6: 3X, 1.8 mm, Izz 795 reads ~76 (frame)");
	B.Check("Gavin wheel tangential stiffness", KtFe * 1.0e-3, 130.0, 190.0, "N/mm", "Gavin Fig. 7: 3X, 1.8 mm, Izz 795 reads ~158");

	{
		const double EA = 206.0e9 * 0.25 * KPi * Square(1.83e-3);
		auto StrainPerN = [&](int Kind) {
			FWheelLoadCase C;
			C.LoadN = NodeDirection(G, NodeR, Kind) * 100.0;
			C.CentreNode = NodeR;
			C.bPrestressStiffness = false;
			C.bAllowSlack = false;
			const FWheelLoadResult R = G.Solve(C);
			return std::fabs(R.DeltaN[3]) / EA / 100.0 * 1.0e6;
		};
		const double Er = StrainPerN(Up);
		const double El = StrainPerN(Side);
		const double Et = StrainPerN(Back);
		B.Printf("  right pulling spoke strain per N at its own node: radial %.3f, lateral %.3f, tangential %.3f microstrain/N", Er, El, Et);
		B.Printf("  (Gavin Table 3, 3X: radial 0.989, 'lateral' 0.887, 'tangential' 3.151. His two last rows are interchanged: across");
		B.Printf("   2X/3X/4X this model gives lateral 3.155/3.181/3.212 against his 'tangential' 3.124/3.151/3.183, and tangential");
		B.Printf("   1.071/0.816/0.737 against his 'lateral' 1.128/0.887/0.811; his own Figs. 6-7 and a hand check agree with the labels here.)");
		B.Check("spoke strain, radial load", Er, 0.89, 1.09, "ue/N", "Gavin Table 3, 3X: 0.989");
		B.Check("spoke strain, lateral load", El, 2.84, 3.47, "ue/N", "Gavin Table 3, 3X, the row printed 'tangential': 3.151");
		B.Check("spoke strain, tangential load", Et, 0.78, 1.00, "ue/N", "Gavin Table 3, 3X, the row printed 'lateral': 0.887");

		// The lab test: load at the axle through a 700 kPa tyre, gauged spoke at the
		// bottom; Gavin reproduced it with five point loads over 20 deg, Po/Pi = 0.77.
		FWheelLoadCase C;
		C.LoadN = NodeDirection(G, NodeR, Up) * 300.0;
		C.CentreNode = NodeR;
		C.bPrestressStiffness = false;
		C.bAllowSlack = false;
		C.NodeShares = { 0.77, 1.0, 1.0, 1.0, 0.77 };    // nodes every 5 deg = 20 deg arc
		const FWheelLoadResult R = G.Solve(C);
		const double Measured = std::fabs(R.DeltaN[3]) / EA / 300.0 * 1.0e6;
		B.Printf("  through a tyre (5 loads over 20 deg): %.3f microstrain/N, i.e. %.3f N/ue (Gavin measured 1.439 N/ue)", Measured, 1.0 / Measured);
		B.Check("bottom spoke strain through the tyre", 1.0 / Measured, 1.439 * 0.85, 1.439 * 1.12, "N/ue",
			"Gavin Fig. 8, 3X static test, 1.439 N/ue; his Po/Pi was fitted with the elastic foundation, 5-7 % stiffer than a frame");
	}

	{
		B.Printf("  lacing      radial N/mm   lateral N/mm   tangential N/mm");
		double Kr[3] = {}, Kt[3] = {};
		for (int X = 2; X <= 4; ++X)
		{
			FSpokedWheelModel M;
			M.Build(GavinWheel(X, 2));
			const int Node = M.Spokes()[3].RimNode;
			Kr[X - 2] = PointStiffness(M, Up, Node);
			Kt[X - 2] = PointStiffness(M, Back, Node);
			B.Printf("  %dX          %8.0f       %8.1f        %8.1f", X, Kr[X - 2] * 1.0e-3, PointStiffness(M, Side, Node) * 1.0e-3, Kt[X - 2] * 1.0e-3);
		}
		B.Check("radial 2X / 3X", Kr[0] / Kr[1], 1.003, 1.04, "", "Gavin p.5: the 2X wheel is 1.7 % stiffer than 3X");
		B.Check("radial 4X / 3X", Kr[2] / Kr[1], 0.96, 0.997, "", "Gavin p.5: the 4X wheel is 1.8 % less stiff than 3X");
		B.Check("tangential 4X / 2X", Kt[2] / Kt[0], 1.3, 3.0, "", "Gavin Fig. 7: 4X is the stiffest to braking and drive (~2x the 2X)");
	}
	{
		double K[3];
		const int Sub[3] = { 1, 2, 4 };
		for (int I = 0; I < 3; ++I)
		{
			FSpokedWheelModel M;
			M.Build(GavinWheel(3, Sub[I]));
			K[I] = PointStiffness(M, Up, M.Spokes()[3].RimNode);
		}
		B.Printf("  convergence: 1, 2, 4 rim elements per spoke span: %.0f, %.0f, %.0f N/mm", K[0] * 1.0e-3, K[1] * 1.0e-3, K[2] * 1.0e-3);
		B.Check("2 elements per span vs 4", K[1] / K[2], 0.99, 1.01, "", "mesh convergence");
	}

	// ------------------------------------------------------------------ YZ250F
	const FBikeReference Bike;
	for (int Which = 0; Which < 2; ++Which)
	{
		const bool bFront = Which == 0;
		const FWheelSpec Spec = bFront ? FrontWheelSpec(Bike) : RearWheelSpec(Bike);
		const FWheelDerived W = DeriveWheel(Spec);
		const FSpokedWheelDerived& D = W.Structure;
		const FRimSpec& Rim = Spec.Structure.Rim;
		B.Section(bFront ? "YZ250F front wheel: 21 x 1.60 rim, 36 spokes" : "YZ250F rear wheel: 19 x 2.15 rim, 36 spokes");
		B.Printf("  rim: %.0f g, U section %.1f mm wide x %.1f mm deep, wall %.2f mm (from the mass), area %.0f mm2",
			Rim.MassKg * 1000.0, (Rim.InnerWidthM + 2.0 * D.Rim.WallThicknessM) * 1000.0, Rim.ProfileHeightM * 1000.0, D.Rim.WallThicknessM * 1000.0, D.Rim.AreaM2 * 1.0e6);
		B.Printf("       Izz %.0f mm4 (in-plane), Irr %.0f mm4 (sideways), J %.0f mm4; neutral axis radius %.1f mm, ERD %.1f mm",
			D.Rim.IzzM4 * 1.0e12, D.Rim.IrrM4 * 1.0e12, D.Rim.JM4 * 1.0e12, D.Rim.CentroidRadiusM * 1000.0, D.Rim.EffectiveRimDiameterM() * 1000.0);
		B.Printf("  spokes: %.2f mm wire, %dX, flange %.0f mm, offset %.0f mm; length (formula, to the ERD) L %.1f / R %.1f mm; bracing %.1f / %.1f deg",
			Spec.Structure.Spoke.DiameterM * 1000.0, Spec.Structure.Hub.Crosses, Spec.Structure.Hub.FlangeDiameterLeftM * 1000.0, Spec.Structure.Hub.FlangeOffsetLeftM * 1000.0,
			D.SpokeLengthLeftM * 1000.0, D.SpokeLengthRightM * 1000.0, D.BracingAngleLeftRad / KDegToRad, D.BracingAngleRightRad / KDegToRad);
		const double Uts = Spec.Structure.Spoke.UltimateStrengthPa;
		B.Printf("  pre-tension from %.1f N m on the nipple: %.0f N (left %.0f, right %.0f), wire stress %.0f MPa = %.0f %% of its strength",
			Spec.Structure.Spoke.NippleTorqueNm, D.TorqueTensionN, D.PreTensionLeftN, D.PreTensionRightN, D.SpokeStressPa * 1.0e-6, 100.0 * D.SpokeStressPa / Uts);
		B.Printf("  rim hoop compression %.1f kN, stress %.0f MPa (%.0f %% of yield)", D.RimHoopCompressionN * 1.0e-3, D.RimHoopStressPa * 1.0e-6, 100.0 * D.RimHoopStressPa / Rim.YieldStrengthPa);
		const double KEf = HetenyiRadialStiffnessNPerM(D.Structure.RimRadiusM, SpokeFoundationStiffness(D.Structure), D.Structure.RimEIzzNm2);
		FWheelLoadCase P;
		P.LoadN = FVec3{ 0.0, 0.0, 100.0 };
		P.bPrestressStiffness = false;
		P.bAllowSlack = false;
		const double KPoint = D.Model.Solve(P).StiffnessNPerM;
		B.Printf("  stiffness at the contact, tyre-spread, prestressed: radial %.1f kN/mm, lateral %.2f kN/mm, tangential %.2f kN/mm",
			D.RadialStiffnessNPerM * 1.0e-6, D.LateralStiffnessNPerM * 1.0e-6, D.TangentialStiffnessNPerM * 1.0e-6);
		B.Printf("  point load, first order: frame %.1f kN/mm vs elastic foundation %.1f kN/mm (ratio %.3f)", KPoint * 1.0e-6, KEf * 1.0e-6, KPoint / KEf);
		B.Printf("  tyre %.0f kN/m: the wheel is %.0f x stiffer radially, %.0f x sideways", W.Tyre.StiffnessNPerM * 1.0e-3,
			D.RadialStiffnessNPerM / W.Tyre.StiffnessNPerM, D.LateralStiffnessNPerM / W.Tyre.StiffnessNPerM);
		B.Printf("  buckling (taco) at %.1f x the pre-tension, i.e. %.1f kN per spoke", D.BucklingTensionScale, D.BucklingTensionScale * std::max(D.PreTensionLeftN, D.PreTensionRightN) * 1.0e-3);
		B.Check(bFront ? "front: frame / elastic foundation" : "rear: frame / elastic foundation", KPoint / KEf, 0.85, 1.02, "", "same comparison as Gavin's wheel above");
		B.Check(bFront ? "front: wheel radial / tyre stiffness" : "rear: wheel radial / tyre stiffness", D.RadialStiffnessNPerM / W.Tyre.StiffnessNPerM, 50.0, 1.0e4, "",
			"BikeEngineering.md 3.2: tens of kN/mm, nearly rigid next to the tyre");
		B.Check(bFront ? "front: pre-tension below buckling" : "rear: pre-tension below buckling", D.BucklingTensionScale, 1.5, 1.0e4, "x",
			"a trued wheel stands with margin");
		B.Check(bFront ? "front: rim hoop stress / yield" : "rear: rim hoop stress / yield", D.RimHoopStressPa / Rim.YieldStrengthPa, 0.0, 0.5, "",
			"7050-T6 yield 469 MPa");

		// Spoke tensions: 1, 3, 5 g on this wheel, the tyre patch spreading the load as it would at that load.
		const double Static = Spec.StaticLoadN;
		B.Printf("  static load on this wheel %.0f N (%.0f %% of %.0f kg)", Static, 100.0 * (bFront ? Bike.FrontShare : 1.0 - Bike.FrontShare), Bike.TotalMassKg());
		const double Gs[4] = { 1.0, 3.0, 5.0, 8.0 };
		for (double Gl : Gs)
		{
			const FTyreLoaded L = TyreUnderLoad(W.Tyre, Spec.Tyre.PressurePa, 0.0, Gl * Static);
			FWheelLoadCase C;
			C.LoadN = FVec3{ 0.0, 0.0, Gl * Static };
			C.SpreadHalfAngleRad = L.PatchHalfAngleRad;
			char Label[96];
			std::snprintf(Label, sizeof(Label), "%.0f g radial (patch +/-%.0f deg)", Gl, L.PatchHalfAngleRad / KDegToRad);
			PrintTensionRow(B, Label, D.Model.Solve(C), 0);
		}
		{
			// Hard braking at the soil's limit on this wheel: 1 g radial plus 0.9 of it backward.
			const FTyreLoaded L = TyreUnderLoad(W.Tyre, Spec.Tyre.PressurePa, 0.0, Static);
			FWheelLoadCase C;
			C.LoadN = FVec3{ -0.9 * Static, 0.0, Static };
			C.SpreadHalfAngleRad = L.PatchHalfAngleRad;
			PrintTensionRow(B, "1 g + braking 0.9 g (packed dirt)", D.Model.Solve(C), 0);
			C.LoadN = FVec3{ 0.0, 0.6 * Static, Static };
			PrintTensionRow(B, "1 g + 0.6 g sideways (rut wall)", D.Model.Solve(C), 0);
		}
		B.Printf("  first spoke goes slack at a ground load of %.0f N = %.1f g on this wheel", D.FirstSlackRadialLoadN, D.FirstSlackRadialLoadN / Static);
		{
			// Past rim strike the ground pushes on the rim through a thin layer of rubber: nearly a point load.
			const double KStrike = W.Tyre.StiffnessNPerM * W.Tyre.MaxDeflectionM;
			double FirstPoint = 1.0e30;
			for (int C = 0; C < 4; ++C)
			{
				FWheelLoadCase Pc;
				Pc.CentreNode = D.Model.SpokeNode(C);
				Pc.LoadN = FVec3{ 0.0, 0.0, 1000.0 };
				const FWheelLoadResult R = D.Model.SolveLinear({ Pc }, true)[0];
				for (size_t I = 0; I < R.DeltaN.size(); ++I)
				{
					if (R.DeltaN[I] < 0.0)
					{
						FirstPoint = std::min(FirstPoint, D.Influence.PreTensionN[I] / (-R.DeltaN[I] / 1000.0));
					}
				}
			}
			B.Printf("  the tyre bottoms (rim strike) at %.0f N = %.1f g; a point load on the rim slackens the first spoke at %.0f N = %.1f g",
				KStrike, KStrike / Static, FirstPoint, FirstPoint / Static);
		}
		B.Check(bFront ? "front: no spoke slack at a 5 g landing" : "rear: no spoke slack at a 5 g landing", D.FirstSlackRadialLoadN / Static, 5.0, 1.0e6, "g",
			"the pre-tension exists to keep every spoke taut (Pippard; Burgoyne & Dilmaghanian)");

		// The runtime table must give what the frame gives.
		{
			const FTyreLoaded L = TyreUnderLoad(W.Tyre, Spec.Tyre.PressurePa, 0.0, Static);
			FWheelLoadCase C;
			C.LoadN = FVec3{ 0.0, 0.0, 2.0 * Static };
			C.SpreadHalfAngleRad = L.PatchHalfAngleRad;
			C.CentreNode = D.Model.SpokeNode(5);
			const FWheelLoadResult R = D.Model.Solve(C);
			double MinFe = 1.0e30;
			for (double T : R.TensionN)
			{
				MinFe = std::min(MinFe, T);
			}
			const double Step = 2.0 * KPi / Spec.Structure.Rim.HoleCount;
			const double MinTable = D.Influence.MinTensionN(5.0 * Step, 2.0 * Static, 0.0, 0.0);
			B.Check(bFront ? "front: influence table vs frame, min tension at 2 g" : "rear: influence table vs frame, min tension at 2 g", MinTable / MinFe, 0.98, 1.02, "",
				"linear superposition (the static spread is used for the table)");
		}
	}
}
