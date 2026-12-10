/**
*** Copyright (c) 2016-2019, Jaguar0625, gimre, BloodyRookie, Tech Bureau, Corp.
*** Copyright (c) 2020-present, Jaguar0625, gimre, BloodyRookie.
*** All rights reserved.
***
*** This file is part of Catapult.
***
*** Catapult is free software: you can redistribute it and/or modify
*** it under the terms of the GNU Lesser General Public License as published by
*** the Free Software Foundation, either version 3 of the License, or
*** (at your option) any later version.
***
*** Catapult is distributed in the hope that it will be useful,
*** but WITHOUT ANY WARRANTY; without even the implied warranty of
*** MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
*** GNU Lesser General Public License for more details.
***
*** You should have received a copy of the GNU Lesser General Public License
*** along with Catapult. If not, see <http://www.gnu.org/licenses/>.
**/

#include "CalculatorUtils.h"
#include "catapult/model/BlockchainConfiguration.h"
#include "catapult/state/AccountActivityBuckets.h"
#include "catapult/state/AccountState.h"
#include <boost/multiprecision/cpp_int.hpp>

namespace catapult { namespace importance {

	// region ImportanceHeightFacade

	namespace {
		class ImportanceHeightFacade : public model::HeightGroupingFacade<model::ImportanceHeight> {
		public:
			ImportanceHeightFacade(model::ImportanceHeight height, Height::ValueType importanceGrouping)
					: HeightGroupingFacade(height, importanceGrouping, "importance search")
					, m_height(height)
			{}

		public:
			void checkBucketHeight(model::ImportanceHeight bucketHeight) const {
				checkHeight(bucketHeight, "importance bucket");

				if (bucketHeight > m_height) {
					std::ostringstream out;
					out << "bucket start height " << bucketHeight<< " cannot be greater than search height " << m_height;
					CATAPULT_THROW_INVALID_ARGUMENT(out.str().c_str());
				}
			}

		private:
			model::ImportanceHeight m_height;
		};
	}

	AccountActivitySummary SummarizeAccountActivity(
			model::ImportanceHeight height,
			Height::ValueType importanceGrouping,
			const state::AccountActivityBuckets& buckets) {
		ImportanceHeightFacade heightFacade(height, importanceGrouping);

		// if height is 1 (representing the first importance group), there is no previous height so set it to 0 to avoid matching
		auto previousHeight = model::ImportanceHeight(1) == height ? model::ImportanceHeight(0) : heightFacade.previous(1);
		auto minHeight = heightFacade.previous(Activity_Bucket_History_Size - Rollback_Buffer_Size - 1);

		auto activitySummary = AccountActivitySummary();
		for (const auto& bucket : buckets) {
			if (bucket.StartHeight < minHeight)
				break;

			heightFacade.checkBucketHeight(bucket.StartHeight);

			activitySummary.TotalFeesPaid = activitySummary.TotalFeesPaid + bucket.TotalFeesPaid;
			activitySummary.BeneficiaryCount += bucket.BeneficiaryCount;

			if (previousHeight == bucket.StartHeight)
				activitySummary.PreviousImportance = Importance(bucket.RawScore);
		}

		return activitySummary;
	}

	// endregion

	// region FinalizeAccountActivity

	void FinalizeAccountActivity(model::ImportanceHeight height, Importance importance, state::AccountActivityBuckets& buckets) {
		buckets.update(height, [importance](auto& bucket) {
			bucket.RawScore = importance.unwrap();
		});
	}

	// endregion

	// region CalculateImportances

	namespace {
		// each importance term below performs all of its multiplications before any of its divisions, so the intermediate
		// product is many orders of magnitude larger than the result it produces
		//
		// boost::multiprecision::uint128_t is a fixed width unchecked type, so an intermediate that does not fit in it is
		// silently reduced modulo 2^128 instead of being widened or rejected; the fee term reaches that bound because its
		// second factor is an account's windowed fee total, which is only bounded by the mosaic supply
		//
		// 256 bits keeps every intermediate in range for all uint64 inputs
		using ImportanceIntermediate = boost::multiprecision::uint256_t;
	}

	void CalculateImportances(
			AccountSummary& accountSummary,
			const ImportanceCalculationContext& context,
			const model::BlockchainConfiguration& config) {
		// note that at least one compiler is known to produce invalid code if you alter calculations in incorrect way
		auto totalChainImportance = config.TotalChainImportance;
		auto mosaicId = config.HarvestingMosaicId;
		auto importanceActivityPercentage = config.ImportanceActivityPercentage;
		auto minHarvesterBalance = config.MinHarvesterBalance;

		// 1. stake
		ImportanceIntermediate stakeImportance = totalChainImportance.unwrap();
		stakeImportance *= accountSummary.pAccountState->Balances.get(mosaicId).unwrap();
		stakeImportance *= (100 - importanceActivityPercentage);
		stakeImportance /= context.ActiveHarvestingMosaics.unwrap() * 100;
		accountSummary.StakeImportance = Importance(static_cast<Importance::ValueType>(stakeImportance));

		// 2. fees paid: importanceActivityPercentage * (minHarvesterBalance / stake) * 0.8 * feePercentage
		ImportanceIntermediate feeImportance(0);
		if (0 < importanceActivityPercentage && 0u < context.TotalFeesPaid.unwrap()) {
			feeImportance = totalChainImportance.unwrap();
			feeImportance *= accountSummary.ActivitySummary.TotalFeesPaid.unwrap();
			feeImportance *= (importanceActivityPercentage * minHarvesterBalance.unwrap() * 8);
			feeImportance /= context.TotalFeesPaid.unwrap() * 1'000;
			feeImportance /= accountSummary.pAccountState->Balances.get(mosaicId).unwrap();
		}

		// 3. beneficiary count: importanceActivityPercentage * (minHarvesterBalance / stake) * 0.2 * beneficiaryCountPercentage
		ImportanceIntermediate beneficiaryCountImportance(0);
		if (0 < importanceActivityPercentage && 0u < context.TotalBeneficiaryCount) {
			beneficiaryCountImportance = totalChainImportance.unwrap();
			beneficiaryCountImportance *= accountSummary.ActivitySummary.BeneficiaryCount;
			beneficiaryCountImportance *= (importanceActivityPercentage * minHarvesterBalance.unwrap() * 2);
			beneficiaryCountImportance /= context.TotalBeneficiaryCount * 1'000;
			beneficiaryCountImportance /= accountSummary.pAccountState->Balances.get(mosaicId).unwrap();
		}

		auto rawActivityImportance = static_cast<Importance::ValueType>(feeImportance + beneficiaryCountImportance);
		accountSummary.ActivityImportance = Importance(rawActivityImportance);
	}

	// endregion
}}
